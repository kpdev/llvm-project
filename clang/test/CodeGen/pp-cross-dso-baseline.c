// This is an investigation test for the current single-link PPC metadata ABI.
// libppowner.so owns Figure and the VisitFigure default implementation.
// libppextension.so independently contributes Figure.Circle and its handler.
// The current linker only sees pp_impl_VisitFigure in the second link and
// correctly diagnoses that it has no local pp_desc_VisitFigure descriptor.
//
// Once cross-DSO registration is implemented, replace this baseline diagnostic
// check with a runtime test that links both DSOs and dispatches to "circle".

// RUN: mkdir -p %t.dir
// RUN: %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-owner.c -o %t.dir/libppowner.so
// RUN: not %clang -fPIC -shared -fuse-ld=lld %S/Inputs/pp-cross-dso-extension.c -L%t.dir -lppowner -Wl,-rpath,%t.dir -o %t.dir/libppextension.so 2>&1 | FileCheck %s --check-prefix=BASELINE

// BASELINE: PPC implementation section has no pp_desc_VisitFigure descriptor
