"""Plant one fault per applicable class in a C definition, retaining the spec ABI."""
from dataclasses import dataclass
from functools import cache
from pathlib import Path
import re

from .config import ROOT, EDITION, rows
from .values import SpecError

# Keep offsets in the original text. Comments, directives and literal contents aren't edit sites.
TOKEN = re.compile(r"""(?P<skip>\s+|//[^\n]*|/\*.*?\*/|\#(?:\\\n|[^\n])*)|
    "(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[A-Za-z_]\w*|
    (?:0[xX][\da-fA-F]+|\d+(?:\.\d*)?(?:[Ee][+-]?\d+)?)[uUlLfF]*|
    >>=|<<=|->|\+\+|--|&&|\|\||<<|>>|[<>=!+\-*/&|^%]=|.""", re.S | re.X)
FLIP = {"==": "!=", "!=": "==", "<": ">=", ">": "<=", "<=": ">", ">=": "<"}
SWAP = {"+": "-", "-": "+", "&": "|", "|": "&"}


def tokens(text):
    return [t for t in TOKEN.finditer(text) if not t.lastgroup]


def close(ts, start, left, right):
    depth = 0
    for i in range(start, len(ts)):
        depth += (ts[i][0] == left) - (ts[i][0] == right)
        if not depth:
            return i
    raise SpecError(f"unbalanced {left}")


@cache
def source(path):
    return path.read_text(encoding="utf-8-sig")


@dataclass(frozen=True)
class Function:
    path: Path
    name: str
    text: str
    brace: int

    def calls(self, name):
        ts = tokens(self.text[self.brace:])
        return any(t[0] == name and ts[i + 1][0] == "(" for i, t in enumerate(ts[:-1]))


def _scan_defs(path, code, name, allow_static):
    matches = []
    ts = tokens(code)
    for i, t in enumerate(ts[:-1]):
        if t[0] != name or ts[i + 1][0] != "(":
            continue
        j = close(ts, i + 1, "(", ")") + 1
        if j >= len(ts) or ts[j][0] != "{":
            continue
        # Calls in control expressions have an extra ')' before the brace.
        start = i
        while start and (ts[start - 1][0].isidentifier() or ts[start - 1][0] == "*"):
            start -= 1
        if not allow_static and any(ts[k][0] == "static" for k in range(start, i)):
            continue
        end = close(ts, j, "{", "}")
        at = ts[start].start()
        matches.append(Function(path, name, code[at:ts[end].end()], ts[j].start() - at))
    return matches


def definition(build, paths, name, *, allow_static_path=None):
    matches = []
    candidates = []
    for path in paths:
        code = source(path)
        if name not in code:
            continue
        candidates.append(path)
        definitions = _scan_defs(path, code, name, allow_static_path == path)
        # Clones follow #include of the entire translation unit. Macros
        # undefined by then must be expanded in their original scope.
        expired = set(re.findall(r"^\s*#\s*undef\s+(\w+)", code, re.M))
        # Mutate the address actually compiled for this W1 edition. Editing
        # the other operand of W1C_ADDR would plant no fault at all.
        if build is not None and build.msc:
            expired.add("W1C_ADDR")
        if build is not None and expired and any(
                token[0] in expired for fn in definitions for token in tokens(fn.text)):
            definitions = _scan_defs(path, build.preprocessed_text(path), name, allow_static_path == path)
        matches.extend(definitions)
    if not matches and build is not None:
        for path in candidates:
            code = build.preprocessed_text(path)
            if name in code:
                matches.extend(_scan_defs(path, code, name, allow_static_path == path))
    if len(matches) != 1:
        raise SpecError(f"found {len(matches)} definitions of {name} in the compare target")
    return matches[0]


def resolve(build, symbol, entry):
    # Link-only fallbacks are never proof targets, even when a lane is absent.
    paths = tuple(p for p in build.files if p.name != "in_game_lanes_stub.c")
    path_set = set(paths)
    wrapper = definition(build, paths, symbol)
    audit = ROOT / "research" / ("integration-demo.tsv" if EDITION == "demo-1.02" else "integration.tsv")
    record = next((r for r in rows(audit) if r["edition"] == EDITION and
                   r["entry"].lower() == entry), {}) if audit.exists() else {}
    live_sym = record.get("checked_target") or record.get("live_symbol")
    live_file = record.get("live_file")
    compiled = record.get("compiled_name")
    if not compiled:
        compiled = next((r["compiled_name"] for r in rows(ROOT / "research/functions.tsv")
                         if r["edition"] == EDITION and r["entry"].lower() == entry), None)
    candidates = [live_sym, compiled, re.sub(r"Blocks?$", "", symbol)]
    for name in candidates:
        if not name or name == symbol or not wrapper.calls(name):
            continue
        if name == record.get("live_symbol") and live_file:
            expected = (ROOT / live_file).resolve()
            if expected not in path_set:
                continue
            try:
                return wrapper, definition(build, (expected,), name, allow_static_path=wrapper.path)
            except SpecError:
                continue
        try:
            return wrapper, definition(build, paths, name, allow_static_path=wrapper.path)
        except SpecError:
            continue
    return wrapper, wrapper


def reverse_loops(ts):
    """Recognize simple signed countdowns. Never make the first index larger."""
    starts, strides = set(), {}
    for i, t in enumerate(ts):
        if t[0] != "for" or ts[i + 1][0] != "(":
            continue
        end = close(ts, i + 1, "(", ")")
        parts = [j for j in range(i + 2, end) if ts[j][0] == ";"]
        if len(parts) != 2:
            continue
        first, second = parts
        var = ts[first + 1][0]
        if not var.isidentifier() or [v[0] for v in ts[first + 2:first + 4]] != [">=", "0"]:
            continue
        step = [v[0] for v in ts[second + 1:end]]
        if step not in (["--", var], [var, "--"]):
            continue
        if [v[0] for v in ts[first - 3:first - 1]] == [var, "="]:
            starts.add(first - 1)
        elif ts[first - 2][0] == "-" and ts[first - 1][0] == "1":
            # count + 1 reads beyond the buffer. Perturb the subtraction
            # in the step instead, visiting alternate elements in bounds.
            strides[first - 2] = (ts[second + 1].start(), ts[end - 1].end(), var + " -= 2")
    return starts, strides


def edits(fn):
    """Return deterministic (kind, start, end, replacement) tuples."""
    ts = tokens(fn.text)
    body = next(i for i, t in enumerate(ts) if t.start() == fn.brace)
    chosen = {}
    starts, strides = reverse_loops(ts)
    pointers = set(re.findall(r"(?:^|[({;,])\s*(?:\w+\s+)*\w+\s*\*\s*(\w+)\s*(?=[,)=;])", fn.text))
    for i in range(body + 1, len(ts) - 1):
        token = ts[i]
        op, prev = token[0], ts[i - 1][0]
        if op in FLIP:
            chosen.setdefault("compare", (token.start(), token.end(), FLIP[op]))
        # In (const T *)&object the closing parenthesis ends a pointer
        # cast, not a left operand. Replacing address-of with | is invalid C.
        address_of = op == "&" and prev == ")" and ts[i - 2][0] == "*"
        if op in SWAP and not address_of and prev not in ("return", "case") and (
                re.fullmatch(r"\w+", prev) or prev in (")", "]")):
            kind = "arithmetic" if op in "+-" else "bitwise"
            if op == "-" and prev in pointers and ts[i + 1][0] in pointers:
                # p + q is invalid C. Halve a pointer distance to perturb
                # the selected record without moving outside the array.
                left, right = ts[i - 1].start(), ts[i + 1].end()
                chosen.setdefault(kind, (left, right, f"(({fn.text[left:right]}) / 2)"))
            else:
                chosen.setdefault(kind, strides.get(i, (token.start(), token.end(), SWAP[op])))
        if op in ("+=", "-=", "&=", "|="):
            kind = "arithmetic" if op[0] in "+-" else "bitwise"
            chosen.setdefault(kind, (token.start(), token.end(), SWAP[op[0]] + "="))
        n = re.fullmatch(r"(0[xX][0-9a-fA-F]+|[0-9]+)([uUlL]*)", op)
        if n and prev != "[" and ts[i + 1][0] != ":" and not (op == "0" and prev == "{" and ts[i + 1][0] == "}"):
            num = n[1]
            val = int(num, 8 if re.fullmatch("0[0-7]+", num) else 0)
            change = val - 1 if i in starts and val else val + 1
            chosen.setdefault("constant", (token.start(), token.end(), str(change) + n[2]))
        if op in ("++", "--") and prev in (";", "{", "}", ")", "else"):
            end = next((t for t in ts[i:] if t[0] in (";", "{", "}", ")")), None)
            if end and end[0] == ";":
                chosen.setdefault("store", (token.start(), end.start(), "(void)0"))
        if op in ("=", "+=", "-=", "|=", "&=", "^=", "++", "--"):
            # A standalone assignment, never a declaration, condition or for clause.
            j = i
            while j > body and ts[j - 1][0] not in (";", "{", "}", ")", "else"):
                j -= 1
            left = "".join(t[0] for t in ts[j:i])
            if not left or (i - j > 1 and ts[j][0].isidentifier() and ts[j + 1][0].isidentifier()):
                continue
            if not re.fullmatch(r"\**\w+(?:(?:->|\.)\w+|\[[^;]+\])*", left):
                continue
            if ts[j - 1][0] == ";" and any(t[0] == "for" for t in ts[max(0, j-10):j]):
                continue
            end = next((t for t in ts[i:] if t[0] in (";", "{", "}")), None)
            if end and end[0] == ";" and (op not in ("++", "--") or ts[i+1][0] == ";"):
                chosen.setdefault("store", (ts[j].start(), end.start(), "(void)0"))
    body_ops = [t[0] for t in ts[body + 1:-1]]
    if body_ops not in ([], ["return", ";"], ["return", "0", ";"]):
        # The Borland point types supported by values.c_type return a struct,
        # including when the outer block wrapper returns void.
        result = re.search(r"\b(void|W2[cD]Point)\s+" + fn.name + r"\s*\(", fn.text[:fn.brace])
        early = " return 0;"
        if result:
            early = " return;" if result[1] == "void" else f" return ({result[1]}){{0}};"
        chosen["return"] = (fn.brace + 1, fn.brace + 1, early)
    return [(kind, *edit) for kind, edit in chosen.items()]


def rename(text, names):
    return TOKEN.sub(lambda t: names.get(t[0], t[0]), text)


def generate(wrapper, live):
    # Include each defining TU once to preserve private types, static helpers and data.
    # When live and wrapper live in different TUs, emit two separate scratch .c files so
    # file-local static helpers and macros can never collide.
    paths = list(dict.fromkeys([live.path, wrapper.path]))
    export = "__declspec(dllexport) "
    plan = []
    if live.path == wrapper.path:
        lines = [f'#include "{live.path.as_posix()}"']
        for i, (kind, start, end, change) in enumerate(edits(live)):
            names = {fn.name: f"{fn.name}__mut_{i}" for fn in (wrapper, live)}
            body = live.text[:start] + change + live.text[end:]
            lines.append(("" if wrapper != live else export) + rename(body, names))
            if wrapper != live:
                lines.append(export + rename(wrapper.text, names))
            plan.append(dict(symbol=names[wrapper.name], fault=kind, offset=start,
                             before=live.text[start:end], after=change))
        return {"mutants.c": "\n\n".join(lines) + "\n"}, paths, plan
    live_lines = [f'#include "{live.path.as_posix()}"']
    wrap_lines = [f'#include "{wrapper.path.as_posix()}"']
    sig = re.sub(r"\bstatic\b", "", live.text[:live.brace]).strip()
    for i, (kind, start, end, change) in enumerate(edits(live)):
        names = {fn.name: f"{fn.name}__mut_{i}" for fn in (wrapper, live)}
        body = live.text[:start] + change + live.text[end:]
        live_lines.append(rename(body, names))
        wrap_lines.append("extern " + rename(sig, names) + ";")
        wrap_lines.append(export + rename(wrapper.text, names))
        plan.append(dict(symbol=names[wrapper.name], fault=kind, offset=start,
                         before=live.text[start:end], after=change))
    return {"mutants_live.c": "\n\n".join(live_lines) + "\n",
            "mutants_wrap.c": "\n\n".join(wrap_lines) + "\n"}, paths, plan
