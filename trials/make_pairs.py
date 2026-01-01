import ast
import random
import re
from decimal import Decimal, getcontext
from pathlib import Path

PRECISION = 60
SAME_WITHIN = Decimal("1e-40")
SEED = 4421
PER_MODULE = {"train-easy": 1000, "interpolate": 2500, "train-hard": 2500, "train-medium": 2500}
MODULES = ["polynomials__expand", "polynomials__collect", "polynomials__simplify_power", "arithmetic__simplify_surd"]
QUESTION = re.compile(r"^(?:Expand|Collect the terms in|Simplify) (.+?)(?: assuming [a-z] is positive)?\.$")
TRIAL_POINTS = 3
HERE = Path(__file__).resolve().parent
CACHE = HERE / "cache"

getcontext().prec = PRECISION


class Unreadable(Exception):
    pass


def evaluate(node, values):
    if isinstance(node, ast.Expression):
        return evaluate(node.body, values)
    if isinstance(node, ast.Constant) and isinstance(node.value, int):
        return Decimal(node.value)
    if isinstance(node, ast.Name):
        return values[node.id]
    if isinstance(node, ast.UnaryOp) and isinstance(node.op, ast.USub):
        return -evaluate(node.operand, values)
    if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "sqrt" and len(node.args) == 1:
        return evaluate(node.args[0], values).sqrt()
    if isinstance(node, ast.BinOp):
        left = evaluate(node.left, values)
        right = evaluate(node.right, values)
        if isinstance(node.op, ast.Add):
            return left + right
        if isinstance(node.op, ast.Sub):
            return left - right
        if isinstance(node.op, ast.Mult):
            return left * right
        if isinstance(node.op, ast.Div):
            return left / right
        if isinstance(node.op, ast.Pow):
            return left ** right
    raise Unreadable(ast.dump(node))


def letters(text):
    return sorted(set(re.findall(r"(?<![a-z])[a-z](?![a-z])", text)))


def same_value(left, right, rng):
    left_tree = ast.parse(left, mode="eval")
    right_tree = ast.parse(right, mode="eval")
    names = letters(left + " " + right)
    for _ in range(TRIAL_POINTS):
        values = {name: Decimal(rng.randint(600, 1700)) / 1000 for name in names}
        a = evaluate(left_tree, values)
        b = evaluate(right_tree, values)
        scale = max(Decimal(1), abs(a), abs(b))
        if abs(a - b) > SAME_WITHIN * scale:
            return False
    return True


def change_digit(answer, rng):
    spots = [match for match in re.finditer(r"\d+", answer)]
    if not spots:
        return None
    spot = rng.choice(spots)
    number = int(spot.group())
    changed = number + rng.choice([-1, 1]) if number > 0 else 1
    return answer[: spot.start()] + str(changed) + answer[spot.end():]


def flip_sign(answer, rng):
    spots = [match.start() for match in re.finditer(r"(?<=\S) [+-] ", answer)]
    if not spots:
        return "-(" + answer + ")" if not answer.startswith("-") else answer[1:]
    at = rng.choice(spots) + 1
    return answer[:at] + ("-" if answer[at] == "+" else "+") + answer[at + 1:]


def pairs_for(split, module, rng):
    lines = (CACHE / f"{split}__{module}.txt").read_text().splitlines()
    rows = []
    taken = 0
    for question, answer in zip(lines[0::2], lines[1::2]):
        match = QUESTION.match(question)
        if not match:
            continue
        expression = match.group(1)
        try:
            if not same_value(expression, answer, rng):
                continue
            rows.append((split, module, "true", expression, answer))
            for kind, mutate in (("digit", change_digit), ("sign", flip_sign)):
                wrong = mutate(answer, rng)
                if wrong and not same_value(expression, wrong, rng):
                    rows.append((split, module, kind, expression, wrong))
        except (Unreadable, ArithmeticError, SyntaxError, ValueError):
            continue
        taken += 1
        if taken == PER_MODULE[split]:
            break
    return rows


def main():
    rng = random.Random(SEED)
    rows = []
    for split in PER_MODULE:
        for module in MODULES:
            found = pairs_for(split, module, rng)
            rows.extend(found)
            print(f"{split:<12} {module:<30} {len(found):>6} pairs")
    with open(CACHE / "pairs.tsv", "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join("\t".join(row) for row in rows))
    print(f"{'total':<43} {len(rows):>6} pairs")


if __name__ == "__main__":
    main()