import json
import sys

program = json.load(sys.stdin)
for function in program["functions"]:
    for instr in function["instrs"]:
        op = instr.get("op")
        if op in ("set", "get"):
            sys.exit(f"{function['name']}: from_ssa left a {op} instruction")

json.dump(program, sys.stdout)
