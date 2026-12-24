#include "mull/JunkDetection/CXX/ASTStorage.h"

#include "mull/MutationPoint.h"
#include "rust/mull-cxx-bridge/bridge.rs.h"

#include <clang/AST/GlobalDecl.h>
#include <clang/AST/Mangle.h>
#include <clang/AST/RecursiveASTVisitor.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Basic/FileManager.h>
#include <clang/Frontend/CompilerInstance.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/Path.h>
#if LLVM_VERSION_MAJOR >= 20
#include <llvm/Support/VirtualFileSystem.h>
#endif
#if LLVM_VERSION_MAJOR > 21
#include <clang/Driver/CreateASTUnitFromArgs.h>
#endif
#include <iterator>
#include <sstream>

using namespace mull;
using namespace llvm;

class DeclVisitor : public clang::RecursiveASTVisitor<DeclVisitor> {

public:
  DeclVisitor(clang::SourceManager &sourceManager, std::vector<clang::Decl *> &decls)
      : sourceManager(sourceManager), declarations(decls) {}

  bool VisitFunctionTemplateDecl(clang::FunctionTemplateDecl *decl) {
    addDecl(decl);
    return true;
  }

  bool VisitFunctionDecl(clang::FunctionDecl *decl) {
    addDecl(decl);
    return true;
  }

private:
  void addDecl(clang::Decl *decl) {
    if (!decl->hasBody()) {
      return;
    }
    if (sourceManager.isInSystemHeader(decl->getSourceRange().getBegin())) {
      return;
    }
    declarations.push_back(decl);
  }

  clang::SourceManager &sourceManager;
  std::vector<clang::Decl *> &declarations;
};

/// Definitions that get code: instantiations and lambda call operators too, not template patterns
class FunctionVisitor : public clang::RecursiveASTVisitor<FunctionVisitor> {
public:
  FunctionVisitor(clang::ASTContext &context,
                  std::unordered_map<std::string, clang::FunctionDecl *> &functions)
      : sourceManager(context.getSourceManager()), mangler(context.createMangleContext()),
        functions(functions) {}

  bool shouldVisitTemplateInstantiations() const {
    return true;
  }
  /// Lambda classes are implicit
  bool shouldVisitImplicitCode() const {
    return true;
  }

  bool VisitFunctionDecl(clang::FunctionDecl *decl) {
    /// Implicit constructors run the default member initializers
    bool implicit = decl->isImplicit() && !llvm::isa<clang::CXXConstructorDecl>(decl);
    if (!decl->doesThisDeclarationHaveABody() || implicit || decl->isInvalidDecl() ||
        decl->isDependentContext() || !mangler->shouldMangleDeclName(decl) ||
        sourceManager.isInSystemHeader(decl->getLocation())) {
      return true;
    }
    if (auto ctor = llvm::dyn_cast<clang::CXXConstructorDecl>(decl)) {
      add(clang::GlobalDecl(ctor, clang::Ctor_Complete), decl);
      add(clang::GlobalDecl(ctor, clang::Ctor_Base), decl);
    } else if (auto dtor = llvm::dyn_cast<clang::CXXDestructorDecl>(decl)) {
      add(clang::GlobalDecl(dtor, clang::Dtor_Complete), decl);
      add(clang::GlobalDecl(dtor, clang::Dtor_Base), decl);
      if (dtor->isVirtual()) {
        add(clang::GlobalDecl(dtor, clang::Dtor_Deleting), decl);
      }
    } else {
      add(clang::GlobalDecl(decl), decl);
    }
    return true;
  }

private:
  void add(clang::GlobalDecl global, clang::FunctionDecl *decl) {
    std::string name;
    llvm::raw_string_ostream stream(name);
    mangler->mangleName(global, stream);
    functions.emplace(std::move(stream.str()), decl);
  }

  clang::SourceManager &sourceManager;
  std::unique_ptr<clang::MangleContext> mangler;
  std::unordered_map<std::string, clang::FunctionDecl *> &functions;
};

ASTUnitWrapper::ASTUnitWrapper(std::unique_ptr<clang::ASTUnit> ast) : ast(std::move(ast)) {
  if (this->ast) {
    recordDeclarations();
    recordFileEntries();
  }
}

clang::SourceManager &ASTUnitWrapper::getSourceManager() {
  return ast->getSourceManager();
}

clang::ASTContext &ASTUnitWrapper::getASTContext() {
  return ast->getASTContext();
}

bool ASTUnitWrapper::isInSystemHeader(clang::SourceLocation &location) {
  return ast->getSourceManager().isInSystemHeader(location);
}

/// Files that are not on disk, e.g. in-memory sources in tests, match by name
static std::string realPathOrSelf(llvm::StringRef path) {
  llvm::SmallString<PATH_MAX> realPath;
  if (llvm::sys::fs::real_path(path, realPath)) {
    return path.str();
  }
  return std::string(realPath);
}

clang::FileID ASTUnitWrapper::findFileID(const mull::SourceLocation &sourceLocation) {
  assert(!sourceLocation.isNull() && "Missing debug information?");

  clang::FileID file = findFileID(sourceLocation.filePath);
  return file.isValid() ? file : findFileID(sourceLocation.unitFilePath);
}

clang::FileID ASTUnitWrapper::findFileID(const std::string &filePath) {
  auto cached = filesByPath.find(filePath);
  if (cached != filesByPath.end()) {
    return cached->second;
  }
  clang::FileID file;
  auto realPath = realPathOrSelf(filePath);
  auto it = filesByRealPath.find(realPath);
  if (it == filesByRealPath.end()) {
    /// Translating a file can load the source locations of a PCH, and with them more files
    recordFileEntries();
    it = filesByRealPath.find(realPath);
  }
  if (it != filesByRealPath.end()) {
    file = ast->getSourceManager().translateFile(it->second);
  }
  filesByPath.emplace(filePath, file);
  return file;
}

void ASTUnitWrapper::recordFileEntries() {
  auto &sourceManager = ast->getSourceManager();
  size_t fileCount = std::distance(sourceManager.fileinfo_begin(), sourceManager.fileinfo_end());
  if (fileCount == recordedFileCount) {
    return;
  }
  recordedFileCount = fileCount;
  for (auto it = sourceManager.fileinfo_begin(); it != sourceManager.fileinfo_end(); it++) {
#if LLVM_VERSION_MAJOR >= 18
    llvm::StringRef currentSourceFilePath = it->first.getName();
#else
    llvm::StringRef currentSourceFilePath = it->first->getName();
#endif

    /// In LLVM 6, it->first->getName() does not expand to full path for header files.
    if (!llvm::sys::path::is_absolute(currentSourceFilePath)) {
#if LLVM_VERSION_MAJOR >= 18
      currentSourceFilePath = it->first.getFileEntry().tryGetRealPathName();
#else
      currentSourceFilePath = it->first->tryGetRealPathName();
#endif
    }
    /// Not translated to a FileID here: that can load a PCH's source locations, which
    /// adds files to the table being iterated and invalidates the iterator
    filesByRealPath.emplace(realPathOrSelf(currentSourceFilePath), it->first);
  }
}

clang::SourceLocation ASTUnitWrapper::getLocation(const mull::SourceLocation &sourceLocation) {
  clang::FileID file = findFileID(sourceLocation);
  if (file.isInvalid()) {
    return clang::SourceLocation();
  }
  assert(!sourceLocation.isNull());
  /// Same as ASTUnit::getLocation without looking up the file each time
  auto &sourceManager = ast->getSourceManager();
  auto location = sourceManager.getMacroArgExpandedLocation(
      sourceManager.translateLineCol(file, sourceLocation.line, sourceLocation.column));
  assert(location.isValid());
  return location;
}

clang::CharSourceRange ASTUnitWrapper::getFileRange(clang::SourceLocation begin,
                                                    clang::SourceLocation end) {
  /// Macro arguments map to where they are written, invalid if the range is partly in a macro body
  return clang::Lexer::makeFileCharRange(clang::CharSourceRange::getTokenRange(begin, end),
                                         ast->getSourceManager(),
                                         ast->getASTContext().getLangOpts());
}

struct SortLocationComparator {
  explicit SortLocationComparator(clang::SourceManager &sourceManager)
      : sourceManager(sourceManager), cmp(sourceManager) {}

  bool operator()(const clang::Decl *lhs, const clang::Decl *rhs) const {
    return cmp(lhs->getSourceRange().getBegin(), rhs->getSourceRange().getBegin());
  }

  clang::SourceManager &sourceManager;
  clang::BeforeThanCompare<clang::SourceLocation> cmp;
};

struct UniqueLocationComparator {
  explicit UniqueLocationComparator(clang::SourceManager &sourceManager)
      : sourceManager(sourceManager), cmp(sourceManager) {}

  bool operator()(const clang::Decl *lhs, const clang::Decl *rhs) const {
    return !cmp(lhs->getSourceRange().getEnd(), rhs->getSourceRange().getBegin());
  }

  clang::SourceManager &sourceManager;
  clang::BeforeThanCompare<clang::SourceLocation> cmp;
};

void ASTUnitWrapper::recordDeclarations() {
  assert(ast);
  clang::SourceManager &sourceManager = ast->getSourceManager();
  DeclVisitor visitor(sourceManager, decls);
  visitor.TraverseDecl(ast->getASTContext().getTranslationUnitDecl());

  SortLocationComparator sortComparator(sourceManager);
  std::sort(decls.begin(), decls.end(), sortComparator);

  UniqueLocationComparator uniqueComparator(sourceManager);
  auto last = std::unique(decls.begin(), decls.end(), uniqueComparator);
  decls.erase(last, decls.end());
}

clang::Decl *ASTUnitWrapper::getDecl(clang::SourceLocation &location) {
  if (decls.empty()) {
    return nullptr;
  }
  clang::BeforeThanCompare<clang::SourceLocation> comparator(ast->getSourceManager());

  auto lower = std::lower_bound(decls.begin(),
                                decls.end(),
                                location,
                                [&](const clang::Decl *decl, const clang::SourceLocation &loc) {
                                  return comparator(decl->getSourceRange().getEnd(), loc);
                                });

  if (lower == decls.end()) {
    return nullptr;
  }

  if (comparator((*lower)->getSourceRange().getBegin(), location) &&
      comparator(location, (*lower)->getSourceRange().getEnd())) {
    return *lower;
  }

  return nullptr;
}

void ASTUnitWrapper::recordFunctions() {
  assert(ast);
  functionsByName.emplace();
  FunctionVisitor visitor(ast->getASTContext(), *functionsByName);
  visitor.TraverseDecl(ast->getASTContext().getTranslationUnitDecl());
}

clang::FunctionDecl *ASTUnitWrapper::getFunction(const std::string &mangledName) {
  if (!ast || mangledName.empty()) {
    return nullptr;
  }
  if (!functionsByName) {
    recordFunctions();
  }
  auto it = functionsByName->find(mangledName);
  return it == functionsByName->end() ? nullptr : it->second;
}

std::string ASTUnitWrapper::getMangledName(const clang::FunctionDecl *function) {
  assert(ast);
  if (!mangler) {
    mangler.reset(ast->getASTContext().createMangleContext());
  }
  if (!mangler->shouldMangleDeclName(function)) {
    return function->getNameAsString();
  }
  std::string name;
  llvm::raw_string_ostream stream(name);
  mangler->mangleName(clang::GlobalDecl(function), stream);
  return stream.str();
}

bool ASTUnitWrapper::hasAST() const {
  return ast != nullptr;
}

ASTStorage::ASTStorage(const MullDiagnostics &diagnostics,
                       const std::string &cxxCompilationDatabasePath,
                       const std::string &cxxCompilationFlags,
                       const std::unordered_map<std::string, std::string> &bitcodeCompilationFlags)
    : diagnostics(diagnostics),
      compilationDatabase(CompilationDatabase::fromFile(
          diagnostics, cxxCompilationDatabasePath, cxxCompilationFlags, bitcodeCompilationFlags)) {}

ASTUnitWrapper *ASTStorage::findAST(const mull::SourceLocation &sourceLocation) {
  const std::string &sourceFile = sourceLocation.unitFilePath;
  if (auto it = astUnits.find(sourceFile); it != astUnits.end()) {
    return it->second.get();
  }
  if (llvm::sys::fs::exists(sourceFile)) {
    return findAST(sourceFile);
  }

  if (sourceFile == "/in-memory-file.cc") {
    const std::string &unitSourceFile = sourceLocation.filePath;
    return findAST(unitSourceFile);
  }

  diagnostics.warning("ASTUnitWrapper: source location does not exist: " + sourceFile);
  return nullptr;
}

ASTUnitWrapper *ASTStorage::findAST(const std::string &sourceFile) {
  if (astUnits.count(sourceFile)) {
    return astUnits.at(sourceFile).get();
  }

  auto &[compiler, flags] = compilationDatabase.compilationFlagsForFile(sourceFile);
  std::vector<const char *> args({ compiler.c_str() });
  for (auto &flag : flags) {
    args.push_back(flag.c_str());
  }
  if (args.size() == 1) {
    args.push_back(sourceFile.c_str());
  }
#if LLVM_VERSION_MAJOR >= 21
  clang::DiagnosticOptions diagOpts;
#endif

  clang::IntrusiveRefCntPtr<clang::DiagnosticsEngine> diagnosticsEngine(
      clang::CompilerInstance::createDiagnostics(
#if LLVM_VERSION_MAJOR < 20
          new clang::DiagnosticOptions
#elif LLVM_VERSION_MAJOR == 20
          *llvm::vfs::getRealFileSystem(), new clang::DiagnosticOptions
#elif LLVM_VERSION_MAJOR >= 21
          *llvm::vfs::getRealFileSystem(), diagOpts
#endif
          ));

#if LLVM_VERSION_MAJOR > 21
  auto ast = clang::CreateASTUnitFromCommandLine(args.data(),
                                                 args.data() + args.size(),
                                                 std::make_shared<clang::PCHContainerOperations>(),
                                                 std::make_shared<clang::DiagnosticOptions>(),
                                                 diagnosticsEngine,
                                                 "");
#else
  auto ast = clang::ASTUnit::LoadFromCommandLine(args.data(),
                                                 args.data() + args.size(),
                                                 std::make_shared<clang::PCHContainerOperations>(),
#if LLVM_VERSION_MAJOR >= 21
                                                 std::make_shared<clang::DiagnosticOptions>(),
#endif
                                                 diagnosticsEngine,
                                                 "");
#endif

  bool hasErrors = (ast == nullptr) || diagnosticsEngine->hasErrorOccurred() ||
                   diagnosticsEngine->hasUnrecoverableErrorOccurred() ||
                   diagnosticsEngine->hasUncompilableErrorOccurred() ||
                   diagnosticsEngine->hasFatalErrorOccurred();
  if (hasErrors) {
    std::stringstream message;
    message << "Cannot parse file: '" << sourceFile << "':\n";
    for (auto &arg : args) {
      message << arg << " ";
    }
    message << "\n";
    message << "Make sure that the flags provided to Mull are the same flags "
               "that are used for normal compilation.";
    diagnostics.warning(message.str());
  }

  auto threadSafeAST = new ASTUnitWrapper(std::unique_ptr<clang::ASTUnit>(std::move(ast)));
  astUnits[sourceFile] = std::unique_ptr<ASTUnitWrapper>(threadSafeAST);
  return threadSafeAST;
}

void ASTStorage::setAST(const std::string &sourceFile, std::unique_ptr<ASTUnitWrapper> astUnit) {
  astUnits[sourceFile] = std::move(astUnit);
}
