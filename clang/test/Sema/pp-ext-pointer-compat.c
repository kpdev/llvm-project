// RUN: %clang_cc1 -fsyntax-only -Wincompatible-pointer-types -verify %s

// A non-record pointee has no RecordDecl. The PPC pointer compatibility
// check must reject mixed record/non-record pairs without dereferencing null.

struct Foo {
  int x;
};

void assignment_record_from_nonrecord(struct Foo *record, int *nonrecord) {
  record = nonrecord; // expected-warning {{incompatible pointer types}}
}

void assignment_nonrecord_from_record(struct Foo *record, int *nonrecord) {
  nonrecord = record; // expected-warning {{incompatible pointer types}}
}

void initialization_record_from_nonrecord(int *nonrecord) {
  struct Foo *record = nonrecord; // expected-warning {{incompatible pointer types}}
}

void initialization_nonrecord_from_record(struct Foo *record) {
  int *nonrecord = record; // expected-warning {{incompatible pointer types}}
}
