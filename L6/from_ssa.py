import json
import sys
from typing import Any

from L2.build_cfg import Instruction


def from_ssa(instrs: list[Instruction], params: list[dict[str, Any]]) -> list[Instruction]:
    """Convert one function out of SSA using ordinary copies."""
    next_id: int = 0

    def newname(shadow: str) -> str:
        nonlocal next_id
        while True:
            next_id += 1
            name = f"{shadow}.s{next_id}"
            if name not in used_names:
                return name

    def instr_id(instr: Instruction, dest: str, source: str, typ: Any) -> Instruction:
        copy = instr.copy()
        copy.update(op="id", dest=dest, type=typ, args=[source])
        return copy

    used_names: set[str] = {param["name"] for param in params}
    shadow_types: dict[str, Any] = {}

    for instr in instrs:
        if "dest" in instr:
            dest = instr["dest"]
            used_names.add(dest)
            if instr["op"] == "get":
                shadow_types[dest] = instr["type"]

    slot_names: dict[str, str] = {shadow: newname(shadow) for shadow in shadow_types}
    result: list[Instruction] = []
    for instr in instrs:
        op = instr.get("op")
        if op == "set":
            shadow, current = instr["args"]
            instr = instr_id(instr, slot_names[shadow], current, shadow_types[shadow])
        elif op == "get":
            dest = instr["dest"]
            instr = instr_id(instr, dest, slot_names[dest], instr["type"])
        result.append(instr)

    return result


if __name__ == "__main__":
    program = json.load(sys.stdin)
    for function in program["functions"]:
        function["instrs"] = from_ssa(function["instrs"], function.get("args", []))
    print(json.dumps(program, indent=2))
