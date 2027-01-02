#include "mull/JunkDetection/CXX/CXXJunkDetector.h"

#include "mull/JunkDetection/CXX/CallOperands.h"
#include "mull/JunkDetection/CXX/Visitors/BinaryVisitor.h"
#include "mull/JunkDetection/CXX/Visitors/NegateConditionVisitor.h"
#include "mull/JunkDetection/CXX/Visitors/RemoveVoidFunctionVisitor.h"
#include "mull/JunkDetection/CXX/Visitors/ReplaceCallVisitor.h"
#include "mull/JunkDetection/CXX/Visitors/UnaryVisitor.h"
#include "mull/JunkDetection/CXX/Visitors/VarDeclVisitor.h"
#include "mull/MutationPoint.h"
#include "mull/Mutators/CXX/RemoveNegation.h"
#include "mull/Mutators/Mutator.h"
#include "rust/mull-cxx-bridge/bridge.rs.h"

#include <clang/AST/ParentMapContext.h>
#include <clang/Lex/Lexer.h>
#include <irm/IRMutation.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/IntrinsicInst.h>
#include <optional>

using namespace mull;

CXXJunkDetector::CXXJunkDetector(const MullDiagnostics &diagnostics, ASTStorage &astStorage,
                                 const CallFilter *callFilter, bool debugFilters)
    : diagnostics(diagnostics), astStorage(astStorage), callFilter(callFilter),
      debugFilters(debugFilters) {}

/// IR `shl` and `mul` have no signedness: keeps the variant the source type computes in
/// The replacement of a call keeps evaluating its object and arguments, like the IR does.
/// None if one of them has no source text.
static std::optional<std::string> callReplacement(ASTUnitWrapper &ast, const clang::CallExpr *call,
                                                  const std::string &value) {
  std::vector<std::string> operands;
  for (const clang::Expr *operand : callOperands(call)) {
    clang::CharSourceRange range =
        ast.getFileRange(operand->getSourceRange().getBegin(), operand->getSourceRange().getEnd());
    if (range.isInvalid()) {
      return std::nullopt;
    }
    operands.push_back(clang::Lexer::getSourceText(
                           range, ast.getSourceManager(), ast.getASTContext().getLangOpts())
                           .str());
  }
  if (operands.empty()) {
    return value;
  }
  std::string replacement;
  for (const std::string &operand : operands) {
    replacement += "(void)(" + operand + "), ";
  }
  if (value.empty()) {
    // A removed void call
    replacement.resize(replacement.size() - 2);
    return operands.size() == 1 ? replacement : "(" + replacement + ")";
  }
  return "(" + replacement + value + ")";
}

static bool matchesSignedness(MutationPoint *point, const clang::Stmt *expression) {
  irm::Signedness signedness = point->getIRMutator()->signedness();
  auto *binary = llvm::dyn_cast<clang::BinaryOperator>(expression);
  if (signedness == irm::Signedness::Any || !binary) {
    return true;
  }
  clang::QualType type = binary->getType();
  if (auto *compound = llvm::dyn_cast<clang::CompoundAssignOperator>(binary)) {
    type = compound->getComputationResultType();
  }
  /// Dependent types, when the instantiation is not found, are taken as signed
  bool isUnsigned = type->hasUnsignedIntegerRepresentation();
  return isUnsigned == (signedness == irm::Signedness::Unsigned);
}

/// The function the mutated code is written in, which is not the IR function when inlined
static std::string linkageName(MutationPoint *point) {
  auto *instruction = llvm::dyn_cast<llvm::Instruction>(point->getOriginalValue());
  if (!instruction || !instruction->getDebugLoc()) {
    return {};
  }
  llvm::DISubprogram *subprogram = instruction->getDebugLoc()->getScope()->getSubprogram();
  if (!subprogram) {
    return {};
  }
  llvm::StringRef name = subprogram->getLinkageName();
  if (name.empty() && subprogram->getDeclaration()) {
    name = subprogram->getDeclaration()->getLinkageName();
  }
  return name.str();
}

static bool contains(clang::SourceManager &sourceManager, clang::SourceRange range,
                     clang::SourceLocation location) {
  clang::BeforeThanCompare<clang::SourceLocation> before(sourceManager);
  return !before(location, range.getBegin()) && !before(range.getEnd(), location);
}

/// The function or, for a constructor, the default member initializer written at the location
static clang::Decl *enclosingDecl(clang::FunctionDecl *function,
                                  clang::SourceManager &sourceManager,
                                  clang::SourceLocation location) {
  /// Clang 16 collapses the range of an instantiated lambda call operator, its body keeps one
  clang::Stmt *body = function->getBody();
  if (contains(sourceManager, function->getSourceRange(), location) ||
      (body && contains(sourceManager, body->getSourceRange(), location))) {
    return function;
  }
  if (auto ctor = llvm::dyn_cast<clang::CXXConstructorDecl>(function)) {
    for (clang::FieldDecl *field : ctor->getParent()->fields()) {
      if (field->hasInClassInitializer() &&
          contains(sourceManager, field->getSourceRange(), location)) {
        return field;
      }
    }
  }
  return nullptr;
}

/// The definition the IR comes from: an instantiation, unlike the template its operators have types
static clang::Decl *emittedDecl(ASTUnitWrapper &ast, MutationPoint *point,
                                clang::SourceLocation location) {
  clang::FunctionDecl *function = ast.getFunction(linkageName(point));
  return function ? enclosingDecl(function, ast.getSourceManager(), location) : nullptr;
}

static bool isConstructorOrDestructor(const std::string &name) {
  llvm::ItaniumPartialDemangler demangler;
  return !demangler.partialDemangle(name.c_str()) && demangler.isCtorOrDtor();
}

/// Other calls can have the location of the source call, e.g. the destructors of its temporaries
static bool matchesCallee(ASTUnitWrapper &ast, MutationPoint *point, const clang::CallExpr *call) {
  auto *instruction = llvm::dyn_cast<llvm::CallBase>(point->getOriginalValue());
  if (!instruction || !instruction->getCalledFunction()) {
    return true;
  }
  /// Only builtins like `memcpy` become intrinsics, `llvm.lifetime.end` and others are not calls
  if (llvm::isa<llvm::IntrinsicInst>(instruction)) {
    return call->getBuiltinCallee() != 0;
  }

  const clang::FunctionDecl *callee = call->getDirectCallee();
  /// Can be an explicit destructor call
  if (!callee && call->getCallee()->isTypeDependent()) {
    return true;
  }
  std::string emitted = instruction->getCalledFunction()->getName().str();
  bool destructor = llvm::isa_and_nonnull<clang::CXXDestructorDecl>(callee);
  /// Not compared by name: a destructor has several and can be an alias of the base class one
  if (destructor || isConstructorOrDestructor(emitted)) {
    return destructor && isConstructorOrDestructor(emitted);
  }

  /// The emitted name can differ: devirtualized calls, `printf` turned into `puts`, etc.
  auto *method = llvm::dyn_cast_or_null<clang::CXXMethodDecl>(callee);
  if (!callee || callee->isDependentContext() || callee->getBuiltinID() ||
      callee->isMultiVersion() || (method && method->isVirtual())) {
    return true;
  }
  std::string expected = ast.getMangledName(callee);
  /// Unnamed types are numbered in the order of mangling, which is not the same in the codegen
  if (expected.find("$_") != std::string::npos) {
    return true;
  }
  /// LLVM adds suffixes to the clones, e.g. `.specialized.1`
  return emitted == expected || emitted.rfind(expected + ".", 0) == 0;
}

/// Qualified callee name without template arguments, parameter lists, or inline/anonymous
/// namespaces (e.g. `std::vector::reserve`, `std::basic_string::reserve`).
static std::string qualifiedCalleeName(const clang::FunctionDecl *callee) {
  if (!callee) {
    return {};
  }
  std::string leaf = callee->getNameAsString();
  if (leaf.empty()) {
    return {};
  }
  llvm::SmallVector<llvm::StringRef, 8> scopes;
  for (const clang::DeclContext *ctx = callee->getDeclContext(); ctx; ctx = ctx->getParent()) {
    if (auto *ns = llvm::dyn_cast<clang::NamespaceDecl>(ctx)) {
      if (ns->isInline() || ns->isAnonymousNamespace()) {
        continue;
      }
      llvm::StringRef name = ns->getName();
      if (!name.empty()) {
        scopes.push_back(name);
      }
    } else if (auto *record = llvm::dyn_cast<clang::RecordDecl>(ctx)) {
      llvm::StringRef name = record->getName();
      if (!name.empty()) {
        scopes.push_back(name);
      }
    }
  }
  std::string qualified;
  for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
    qualified.append(it->data(), it->size());
    qualified.append("::");
  }
  qualified.append(leaf);
  return qualified;
}

static bool isCallExcluded(const CallFilter &callFilter, const clang::CallExpr *call,
                           const MullDiagnostics &diagnostics, bool debugFilters) {
  if (!call) {
    return false;
  }
  const clang::FunctionDecl *callee = call->getDirectCallee();
  if (!callee) {
    return false;
  }
  std::string name = qualifiedCalleeName(callee);
  if (name.empty()) {
    return false;
  }
  bool excluded = callFilter.is_excluded(name);
  if (excluded && debugFilters) {
    diagnostics.debug("CallFilter: skipping mutant in excluded call: " + name);
  }
  return excluded;
}

static bool isInsideCallArgument(const clang::CallExpr *call, const clang::Stmt *child) {
  auto *method = llvm::dyn_cast_or_null<clang::CXXMethodDecl>(call->getDirectCallee());
  /// Arg 0 is the receiver object of member operators (e.g. `stream << x`) and of methods with an
  /// explicit object parameter
  bool receiverIsArgument = method && llvm::isa<clang::CXXOperatorCallExpr>(call);
#if LLVM_VERSION_MAJOR >= 18
  receiverIsArgument |= method && method->isExplicitObjectMemberFunction();
#endif
  for (unsigned i = receiverIsArgument ? 1 : 0; i < call->getNumArgs(); ++i) {
    if (call->getArg(i) == child) {
      return true;
    }
  }
  return false;
}

static bool isExcludedByCallFilter(ASTUnitWrapper &ast, const CallFilter &callFilter,
                                   const clang::Stmt *expression, const clang::CallExpr *mutantCall,
                                   const MullDiagnostics &diagnostics, bool debugFilters) {
  if (mutantCall && isCallExcluded(callFilter, mutantCall, diagnostics, debugFilters)) {
    return true;
  }

  clang::ASTContext &context = ast.getASTContext();
  llvm::SmallVector<clang::DynTypedNode, 16> worklist;
  llvm::SmallPtrSet<const void *, 16> visited;
  clang::DynTypedNode startNode = clang::DynTypedNode::create(*expression);
  worklist.push_back(startNode);
  visited.insert(startNode.getMemoizationData());

  while (!worklist.empty()) {
    clang::DynTypedNode current = worklist.pop_back_val();
    const clang::Stmt *currentStmt = current.get<clang::Stmt>();
    for (const clang::DynTypedNode &parent : context.getParents(current)) {
      if (const auto *parentStmt = parent.get<clang::Stmt>()) {
        if (currentStmt) {
          if (auto *parentCall = llvm::dyn_cast<clang::CallExpr>(parentStmt)) {
            if (isInsideCallArgument(parentCall, currentStmt) &&
                isCallExcluded(callFilter, parentCall, diagnostics, debugFilters)) {
              return true;
            }
          }
        }
      } else if (const auto *parentDecl = parent.get<clang::Decl>()) {
        if (llvm::isa<clang::TranslationUnitDecl>(parentDecl) ||
            llvm::isa<clang::NamespaceDecl>(parentDecl)) {
          continue;
        }
        if (auto *fn = llvm::dyn_cast<clang::FunctionDecl>(parentDecl)) {
          auto *method = llvm::dyn_cast<clang::CXXMethodDecl>(fn);
          if (!method || !method->getParent()->isLambda()) {
            continue;
          }
        }
      } else {
        continue;
      }

      const void *key = parent.getMemoizationData();
      if (key && visited.insert(key).second) {
        worklist.push_back(parent);
      }
    }
  }
  return false;
}

static const clang::Stmt *findMutantExpression(MutationPoint *point,
                                               VisitorParameters &visitorParameters,
                                               clang::Decl *decl) {
  switch (point->getMutator()->mutatorKind()) {
  case MutatorKind::CXX_RemoveVoidCall: {
    RemoveVoidFunctionVisitor visitor(visitorParameters);
    visitor.TraverseDecl(decl);
    return visitor.foundMutant();
  }
  case MutatorKind::CXX_ReplaceScalarCallZero:
  case MutatorKind::CXX_ReplaceScalarCallNonZero: {
    ReplaceCallVisitor visitor(visitorParameters);
    visitor.TraverseDecl(decl);
    return visitor.foundMutant();
  }
  case MutatorKind::NegateMutator: {
    NegateConditionVisitor visitor(visitorParameters);
    visitor.TraverseDecl(decl);
    return visitor.foundMutant();
  }
  case MutatorKind::CXX_LessThanToLessOrEqual:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_LT);

  case MutatorKind::CXX_LessOrEqualToLessThan:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_LE);
  case MutatorKind::CXX_GreaterThanToGreaterOrEqual:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_GT);
  case MutatorKind::CXX_GreaterOrEqualToGreaterThan:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_GE);
  case MutatorKind::CXX_EqualToNotEqual:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_EQ);
  case MutatorKind::CXX_NotEqualToEqual:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_NE);
  case MutatorKind::CXX_GreaterThanToLessOrEqual:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_GT);
  case MutatorKind::CXX_GreaterOrEqualToLessThan:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_GE);
  case MutatorKind::CXX_LessThanToGreaterOrEqual:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_LT);
  case MutatorKind::CXX_LessOrEqualToGreaterThan:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_LE);

  case MutatorKind::CXX_AddToSub:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Add);
  case MutatorKind::CXX_AddAssignToSubAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_AddAssign);
  case MutatorKind::CXX_PreIncToPreDec:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_PreInc, decl);
  case MutatorKind::CXX_PostIncToPostDec:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_PostInc, decl);

  case MutatorKind::CXX_SubToAdd: {
    auto *sub = llvm::cast_or_null<clang::BinaryOperator>(cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Sub));
    /// `p - q` of pointers: `p + q` is not a valid program
    if (sub && sub->getLHS()->getType()->isPointerType() &&
        sub->getRHS()->getType()->isPointerType()) {
      return nullptr;
    }
    return sub;
  }
  case MutatorKind::CXX_SubAssignToAddAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_SubAssign);
  case MutatorKind::CXX_PreDecToPreInc:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_PreDec, decl);

  case MutatorKind::CXX_PostDecToPostInc:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_PostDec, decl);

  case MutatorKind::CXX_MulToDiv:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Mul);
  case MutatorKind::CXX_MulAssignToDivAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_MulAssign);

  case MutatorKind::CXX_DivToMul:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Div);
  case MutatorKind::CXX_DivAssignToMulAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_DivAssign);

  case MutatorKind::CXX_RemToDiv:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Rem);
  case MutatorKind::CXX_RemAssignToDivAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_RemAssign);

  case MutatorKind::CXX_BitwiseNotToNoop:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_Not, decl);

  case MutatorKind::CXX_UnaryMinusToNoop:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_Minus, decl);

  case MutatorKind::CXX_LShiftToRShift:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Shl);
  case MutatorKind::CXX_LShiftAssignToRShiftAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_ShlAssign);
  case MutatorKind::CXX_RShiftToLShift:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Shr);
  case MutatorKind::CXX_RShiftAssignToLShiftAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_ShrAssign);

  case MutatorKind::CXX_Bitwise_AndToOr:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_And);
  case MutatorKind::CXX_Bitwise_AndAssignToOrAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_AndAssign);
  case MutatorKind::CXX_Bitwise_OrToAnd:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Or);
  case MutatorKind::CXX_Bitwise_OrAssignToAndAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_OrAssign);
  case MutatorKind::CXX_Bitwise_XorToOr:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Xor);
  case MutatorKind::CXX_Bitwise_XorAssignToOrAssign:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_XorAssign);

  case MutatorKind::CXX_AssignConst:
    return cxx::BinaryVisitor::findMutant(
        visitorParameters, decl, clang::BinaryOperator::Opcode::BO_Assign);
  case MutatorKind::CXX_InitConst: {
    cxx::VarDeclVisitor visitor(visitorParameters);
    visitor.TraverseDecl(decl);
    return visitor.foundMutant();
  }

  case MutatorKind::CXX_RemoveNegation:
    return cxx::UnaryVisitor::findMutant(
        visitorParameters, clang::UnaryOperator::Opcode::UO_LNot, decl);

  default:
    return nullptr;
  }
}

bool CXXJunkDetector::isJunk(MutationPoint *point) {
  if (point->getSourceLocation().isNull()) {
    return true;
  }

  ASTUnitWrapper *ast = astStorage.findAST(point->getSourceLocation());
  if (!ast || !ast->hasAST()) {
    return true;
  }
  clang::SourceLocation location = ast->getLocation(point->getSourceLocation());
  if (location.isInvalid()) {
    return true;
  }
  clang::SourceManager &sourceManager = ast->getSourceManager();

  if (ast->isInSystemHeader(location)) {
    return true;
  }

  clang::Decl *decl = ast->getDecl(location);
  if (clang::Decl *emitted = emittedDecl(*ast, point, location)) {
    decl = emitted;
  }
  if (!decl) {
    return true;
  }

  VisitorParameters visitorParameters = { .sourceManager = sourceManager,
                                          .sourceLocation = location,
                                          .astContext = ast->getASTContext() };

  const clang::Stmt *mutantExpression = findMutantExpression(point, visitorParameters, decl);

  if (!mutantExpression || !matchesSignedness(point, mutantExpression)) {
    return true;
  }

  MutatorKind kind = point->getMutator()->mutatorKind();
  bool replacesCall = kind == MutatorKind::CXX_RemoveVoidCall ||
                      kind == MutatorKind::CXX_ReplaceScalarCallZero ||
                      kind == MutatorKind::CXX_ReplaceScalarCallNonZero;
  auto *mutantCall = replacesCall ? llvm::dyn_cast<clang::CallExpr>(mutantExpression) : nullptr;
  if (mutantCall && !matchesCallee(*ast, point, mutantCall)) {
    return true;
  }

  if (callFilter && !callFilter->is_empty() &&
      isExcludedByCallFilter(
          *ast, *callFilter, mutantExpression, mutantCall, diagnostics, debugFilters)) {
    return true;
  }

  clang::SourceLocation mutantExpressionBeginLoc = mutantExpression->getSourceRange().getBegin();
  /// File locations: a macro argument is where it is written, not at the macro name
  bool startsAtMutation =
      sourceManager.getFileLoc(mutantExpressionBeginLoc) == sourceManager.getFileLoc(location);

  /// There are two types of mutated expressions:
  /// 1) Remove-Void, CallExpr example: its mutation location and its getStart() are the same.
  /// 2) Binary Mutation, BinaryOperator example: its mutation location is
  /// BinaryOperator's getOperatorLoc(), i.e. "+", while the
  /// [getSourceRange().getBegin(), getSourceRange().getEnd()] range is the whole "a + b"
  /// expression.
  clang::SourceLocation sourceLocationEnd =
      startsAtMutation ? mutantExpression->getSourceRange().getEnd() : location;

  // For unary operators we shouldn't consider the location of the whole expression, but only
  // the operator, otherwise it breaks patch reporter in weird ways
  bool startsAtOperator = false;
  if (auto unary = llvm::dyn_cast<clang::UnaryOperator>(mutantExpression)) {
    sourceLocationEnd = unary->getOperatorLoc();
    /// E.g. '!a' is mutated at 'a', the patch has to replace the '!' instead
    startsAtOperator = !unary->isPostfix() &&
                       sourceManager.isBeforeInTranslationUnit(unary->getOperatorLoc(), location);
  }

  /// Init-Const replaces the whole initializer, its mutation location is the variable name.
  /// Call mutators replace the whole call, a member call's location is the member name.
  bool replacesExpression = kind == MutatorKind::CXX_InitConst || replacesCall;
  if (replacesExpression) {
    sourceLocationEnd = mutantExpression->getSourceRange().getEnd();
  }

  clang::SourceLocation sourceLocationBegin =
      (replacesExpression || startsAtOperator) ? mutantExpressionBeginLoc : location;
  clang::CharSourceRange fileRange = ast->getFileRange(sourceLocationBegin, sourceLocationEnd);
  if (fileRange.isInvalid()) {
    return true;
  }

  int beginLine = sourceManager.getExpansionLineNumber(fileRange.getBegin(), nullptr);
  int beginColumn = sourceManager.getExpansionColumnNumber(fileRange.getBegin());
  int endLine = sourceManager.getExpansionLineNumber(fileRange.getEnd(), nullptr);
  int endColumn = sourceManager.getExpansionColumnNumber(fileRange.getEnd());
  clang::SourceLocation mutationLocation = sourceManager.getFileLoc(location);
  int mutationLine = sourceManager.getExpansionLineNumber(mutationLocation, nullptr);
  int mutationColumn = sourceManager.getExpansionColumnNumber(mutationLocation);

  const std::string &sourceFile = point->getSourceLocation().filePath;
  std::string description = MutationKindToString(point->getMutator()->mutatorKind());
  diagnostics.debug(std::string("CXXJunkDetector: mutation \"") + description +
                    "\": " + sourceFile + ":" + std::to_string(mutationLine) + ":" +
                    std::to_string(mutationColumn) + " (end: " + std::to_string(endLine) + ":" +
                    std::to_string(endColumn) + ")");

  if (mutantCall) {
    std::optional<std::string> replacement =
        callReplacement(*ast, mutantCall, point->getReplacement());
    if (!replacement) {
      return true;
    }
    point->setReplacement(*replacement);
  }

  if (replacesExpression || startsAtOperator) {
    point->setBeginLocation(beginLine, beginColumn);
  }
  point->setEndLocation(endLine, endColumn);
  return false;
}
