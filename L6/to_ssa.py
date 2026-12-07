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

    # 0. Constuct map of dest var -> block labels, typename
    defs: dict[str, set[str]] = {param["name"]: {entry} for param in params}
    types: dict[str, Any] = {param["name"]: param["type"] for param in params}
    for label in tree:
        for instr in blocks[label]:
            if "dest" in instr:
                dest = instr["dest"]
                defs.setdefault(dest, set()).add(label)
                types[dest] = instr["type"]

    next_id: int = 0
    def newname(x: str) -> str:
        nonlocal next_id
        while True:
            next_id += 1
            name = f"{x}.{next_id}"
            if name not in defs:
                return name

    def instr_set(shadow, current) -> Instruction:
        return {"op": "set", "args": [shadow, current]}

    def instr_get(x, shadow) -> Instruction:
        return {"op": "get", "dest": shadow, "type": types[x]}

    def instr_undef(x, current) -> Instruction:
        return {"op": "undef", "dest": current, "type": types[x]}

    # 1. Collect DF defs, prepare newname for get-instrs in the future.
    shadows: dict[str, dict[str, str]] = {label: {} for label in tree}
    for x in defs:
        worklist = list(defs[x])
        while worklist:
            source = worklist.pop()
            for target in frontier[source]:
                if x not in shadows[target]:
                    shadows[target][x] = newname(x)
                    worklist.append(target)

    # 2. Rename args along domination tree, add set-instrs for CFG succs
    stacks: dict[str, list[str]] = {x: [] for x in defs}
    for param in params:
        name = param["name"]
        stacks[name].append(name)

    def rename(label: str) -> None:
        pushed: dict[str, int] = {} # variable counter
        block = blocks[label]

        for x, name in shadows[label].items():
            stacks[x].append(name)
            pushed[x] = pushed.get(x, 0) + 1

        # a. Rename the args and dest
        for instr in block:
            if "args" in instr:
                instr["args"] = [stacks[a][-1] for a in instr["args"]]
            if "dest" in instr: 
                dest = instr["dest"]
                instr["dest"] = newname(dest)
                stacks[dest].append(instr["dest"])
                pushed[dest] = pushed.get(dest, 0) + 1

        # b. Insert set-instrs to tail, and get-instrs to head
        block[:0] = [instr_get(x, shadow)
            for x, shadow in shadows[label].items()]

        terminator = None
        if block and block[-1]["op"] in ("jmp", "br"):
            terminator = block.pop()

        for succ in succs[label]:
            for x, shadow in shadows[succ].items():
                if stacks[x]:
                    current = stacks[x][-1]
                else: # dummy case, set/get instr need sth to read
                    current = newname(x)
                    block.append(instr_undef(x, current))
                block.append(instr_set(shadow, current))

        if terminator: block.append(terminator)

        # c. Recursively rename and recover the stacks
        for child in tree[label]:
            rename(child)

        for x, cnt in pushed.items():
            del stacks[x][-cnt:]

    rename(entry)

    # 3. write instrs from blocks by adding label instr back
    result: list[Instruction] = []
    for label, block in blocks.items():
        if label in tree:
            result.append({"label": label})
            result.extend(block)

    return result


if __name__ == "__main__":
    program = json.load(sys.stdin)
    for function in program["functions"]:
        function["instrs"] = to_ssa(function["instrs"], function.get("args", []))
    print(json.dumps(program, indent=2))
