import json
import sys
from typing import Any

from L2.build_cfg import Instruction


def from_ssa(instrs: list[Instruction], params: list[dict[str, Any]]) -> list[Instruction]:
    """Convert one function out of SSA using ordinary copies."""
    # TODO: Collect the types of the shadow variables and reserve ordinary names.
    # TODO: Replace set and get with id instructions in their original positions.
    raise NotImplementedError("from_ssa")


if __name__ == "__main__":
    program = json.load(sys.stdin)
    for function in program["functions"]:
        function["instrs"] = from_ssa(function["instrs"], function.get("args", []))
    print(json.dumps(program, indent=2))
