"""Test LLDB support for PP (procedural-parametric) extension structs."""


import lldb
from lldbsuite.test.decorators import *
from lldbsuite.test.lldbtest import *
from lldbsuite.test import lldbutil


class TestPPStructTypes(TestBase):
    def test_pp_struct_presentation(self):
        self.build()
        exe = self.getBuildArtifact("a.out")
        self.runCmd("file " + exe, CURRENT_EXECUTABLE_SET)

        line = line_number("main.c", "// Set break point at this line.")
        lldbutil.run_break_set_by_file_and_line(
            self, "main.c", line, num_expected_locations=1
        )
        self.runCmd("run", RUN_SUCCEEDED)

        # A specialization is presented with its source-level canonical name,
        # not the generated "__pp_struct_..." name.
        self.expect("ptype sp", substrs=["struct Figure.Circle {"])
        self.expect(
            "ptype sp", substrs=["__pp_struct_Figure__Circle"], matching=False
        )

        # The synthetic children are the logical fields: the generated
        # __pp_head/__pp_tail/__pp_specialization_type machinery is hidden.
        self.expect(
            "frame variable sp",
            substrs=["(struct Figure.Circle) sp =", "(color = 1, a = 5, b = 6)"],
        )
        self.expect(
            "frame variable sp",
            substrs=["__pp_head", "__pp_tail", "__pp_specialization_type"],
            matching=False,
        )

        # A nested specialization (Figure.RectangleCover.Triangle) exercises the
        # recursive head/tail chain: its canonical name must render the full
        # path and frame variable must still flatten it.
        self.expect(
            "ptype nested", substrs=["struct Figure.RectangleCover.Triangle {"]
        )
        self.expect(
            "frame variable nested",
            substrs=[
                "(struct Figure.RectangleCover.Triangle) nested =",
                "color = 2",
            ],
        )
        self.expect(
            "frame variable nested",
            substrs=["__pp_head", "__pp_tail", "__pp_specialization_type"],
            matching=False,
        )

        # A pointer variant specialization mangles to a "_pp_ptr" suffix; its
        # display name renders as "Gen.Ptr*".
        self.expect("ptype ptr_obj", substrs=["PtrGen.Ptr*"])

        # A plain pointer to a PP record keeps the canonical pointee name.
        self.expect("ptype sp_ptr", substrs=["Figure.Circle *"])

    def test_pp_pointer_to_record_variable(self):
        self.build()
        exe = self.getBuildArtifact("a.out")
        self.runCmd("file " + exe, CURRENT_EXECUTABLE_SET)

        line = line_number("main.c", "// Set break point at this line.")
        lldbutil.run_break_set_by_file_and_line(
            self, "main.c", line, num_expected_locations=1
        )
        self.runCmd("run", RUN_SUCCEEDED)

        # frame variable on a pointer to a PP record shows the canonical
        # pointee type.
        self.expect(
            "frame variable sp_ptr",
            substrs=["(struct Figure.Circle *) sp_ptr"],
        )
