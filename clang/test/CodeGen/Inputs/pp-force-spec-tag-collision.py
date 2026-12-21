#!/usr/bin/env python3

import re
import sys

if len(sys.argv) != 3:
    sys.exit("usage: pp-force-spec-tag-collision.py <input.ll> <output.ll>")

src, dst = sys.argv[1], sys.argv[2]
text = open(src, encoding="utf-8").read()

# Non-zero specialization identities become the same synthetic tag. The base
# generalization tag 0 is preserved so registration still starts with it.
call_re = re.compile(
    r"(call void @__pp_register_spec_v2_[A-Za-z0-9_$]+\(ptr @[^,]+, i64 )"
    r"(-?[0-9]+)(, ptr )"
)


def replace_tag(match):
    tag = match.group(2)
    return match.group(1) + ("0" if tag == "0" else "123456789") + match.group(3)


new_text, count = call_re.subn(replace_tag, text)
if count == 0:
    sys.exit("no __pp_register_spec_v2 calls found in " + src)
open(dst, "w", encoding="utf-8", newline="\n").write(new_text)
