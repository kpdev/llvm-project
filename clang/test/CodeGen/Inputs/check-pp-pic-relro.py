#!/usr/bin/env python3
"""Verify that the PPC dispatch table is covered by PT_GNU_RELRO."""

import re
import sys


lines = sys.stdin.read().splitlines()
in_program_headers = False
program_header_types = []
mapping_line = None

for index, line in enumerate(lines):
    stripped = line.strip()
    if stripped == "Program Headers:":
        in_program_headers = True
        continue
    if stripped == "Section to Segment mapping:":
        in_program_headers = False
        mapping_line = index
        break
    if in_program_headers:
        match = re.match(r"^\s*(\S+)\s+0x[0-9a-fA-F]+", line)
        if match:
            program_header_types.append(match.group(1))

if mapping_line is None:
    raise SystemExit("llvm-readobj did not print the section-to-segment mapping")

try:
    relro_index = program_header_types.index("GNU_RELRO")
except ValueError:
    raise SystemExit("shared object has no PT_GNU_RELRO segment")

mapping = {}
for line in lines[mapping_line + 1 :]:
    match = re.match(r"^\s*(\d+)\s+(.*)$", line)
    if match:
        mapping[int(match.group(1))] = match.group(2)

relro_sections = mapping.get(relro_index, "")
if "pp_table_PrintFigure" not in relro_sections:
    raise SystemExit(
        "pp_table_PrintFigure is not covered by PT_GNU_RELRO "
        f"(segment {relro_index}: {relro_sections})"
    )
