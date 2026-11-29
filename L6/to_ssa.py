import json
import sys
from typing import Any

from L2.build_cfg import Instruction, build_cfg, form_blocks
from L5.dominance import dominance_frontier, dominator_tree, dominators


def to_ssa(instrs: list[Instruction], params: list[dict[str, Any]]) -> list[Instruction]:
    """Convert one function to SSA using its typed parameters."""
    blocks = form_blocks(instrs)
    if not blocks:
        return []

    entry = next(iter(blocks))
    succs, preds = build_cfg(blocks)
    dom = dominators(entry, succs, preds)
    tree = dominator_tree(dom)
    frontier = dominance_frontier(dom, preds)

    raise NotImplementedError("to_ssa")


if __name__ == "__main__":
    program = json.load(sys.stdin)
    for function in program["functions"]:
        function["instrs"] = to_ssa(function["instrs"], function.get("args", []))
    print(json.dumps(program, indent=2))
