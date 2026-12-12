//===- PPExtParmVarDeclTest.cpp - PPC PCH serialization tests ------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Basic/FileManager.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Frontend/Utils.h"
#include "clang/Tooling/Tooling.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/Path.h"

#include "gtest/gtest.h"

#include <string>
#include <vector>

using namespace llvm;
using namespace clang;

namespace {

class PPExtParmVarDeclTest : public ::testing::Test {
  void SetUp() override {
    ASSERT_FALSE(sys::fs::createUniqueDirectory("pp-ext-pch-test", TestDir));
  }

  void TearDown() override { sys::fs::remove_directories(TestDir); }

public:
  SmallString<256> TestDir;

  void addFile(StringRef Path, StringRef Contents) {
    ASSERT_FALSE(sys::path::is_absolute(Path));

    SmallString<256> AbsPath(TestDir);
    sys::path::append(AbsPath, Path);
    ASSERT_FALSE(
        sys::fs::create_directories(sys::path::parent_path(AbsPath)));

    std::error_code EC;
    raw_fd_ostream OS(AbsPath, EC);
    ASSERT_FALSE(EC);
    OS << Contents;
  }
};

class PPExtParamFinder : public RecursiveASTVisitor<PPExtParamFinder> {
public:
  bool FoundGenAsSpec = false;

  bool VisitParmVarDecl(ParmVarDecl *P) {
    FoundGenAsSpec |= P->PPExtIsIdentGenAsSpec();
    return true;
  }
};

TEST_F(PPExtParmVarDeclTest, PreservesGenAsSpecThroughPCH) {
  addFile("pp-ext-ident-type.h", R"c(
struct Circle {
  int radius;
};
struct Figure {
  int color;
} < struct Circle; >;

void PCHCheck<struct Figure* f1, struct Figure* f2>() {}
void PCHCheck<struct Figure.void* f1, struct Figure.Circle* f2>() {}
)c");

  SmallString<256> HeaderPath(TestDir);
  sys::path::append(HeaderPath, "pp-ext-ident-type.h");
  SmallString<256> PCHPath(TestDir);
  sys::path::append(PCHPath, "pp-ext-ident-type.pch");

  CreateInvocationOptions CIOpts;
  CIOpts.VFS = vfs::createPhysicalFileSystem();
  DiagnosticOptions DiagOpts;
  IntrusiveRefCntPtr<DiagnosticsEngine> Diags =
      CompilerInstance::createDiagnostics(*CIOpts.VFS, DiagOpts);
  CIOpts.Diags = Diags;

  std::vector<std::string> ArgStorage = {
      "clang", "-x", "c-header", "-emit-pch", HeaderPath.str().str()};
  std::vector<const char *> Args;
  for (const std::string &Arg : ArgStorage)
    Args.push_back(Arg.c_str());

  std::shared_ptr<CompilerInvocation> Invocation =
      createInvocation(Args, CIOpts);
  ASSERT_TRUE(Invocation);
  Invocation->getFrontendOpts().DisableFree = false;

  CompilerInstance Instance(std::move(Invocation));
  Instance.setDiagnostics(Diags.get());
  Instance.getFrontendOpts().OutputFile = PCHPath.str().str();

  GeneratePCHAction Action;
  ASSERT_TRUE(Instance.ExecuteAction(Action));
  ASSERT_FALSE(Diags->hasErrorOccurred());

  std::unique_ptr<ASTUnit> AST = tooling::buildASTFromCodeWithArgs(
      "int pch_consumer;\n",
      {"-x", "c", "-include-pch", PCHPath.str().str()},
      "pp-ext-pch-consumer.c");
  ASSERT_TRUE(AST);

  PPExtParamFinder Finder;
  Finder.TraverseDecl(AST->getASTContext().getTranslationUnitDecl());
  EXPECT_TRUE(Finder.FoundGenAsSpec)
      << "PPExtIdentType::GenAsSpecForMM was not restored from the PCH";
}

} // namespace
