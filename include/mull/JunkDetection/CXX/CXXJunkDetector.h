#pragma once

#include "ASTStorage.h"
#include "mull/JunkDetection/JunkDetector.h"
struct CallFilter;
struct MullDiagnostics;
namespace mull {

class MutationPoint;

class CXXJunkDetector : public JunkDetector {
public:
  CXXJunkDetector(const MullDiagnostics &diagnostics, ASTStorage &storage,
                  const CallFilter *callFilter = nullptr, bool debugFilters = false);
  ~CXXJunkDetector() override = default;

  bool isJunk(MutationPoint *point) override;

private:
  const MullDiagnostics &diagnostics;
  ASTStorage &astStorage;
  const CallFilter *callFilter;
  bool debugFilters;
};

} // namespace mull
