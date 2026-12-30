"""Scan plain game C++ without preprocessing away either side of a guard.

Offsets are character indices into the original text. At declaration level
each balanced parameter list or array suffix is treated as a single token.
"""
from bisect import bisect_right
from dataclasses import dataclass
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCES = {".cpp", ".cc", ".cxx", ".c"}
HEADERS = {".h", ".hpp", ".hh", ".hxx", ".inl"}
TAGS = {"struct", "class", "union", "enum"}
ASM = {"asm", "__asm", "__asm__"}
LEX = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|/\*|["']""", re.S)
TOKEN = re.compile(r"\w+|::|\S")
# A macro that is one whole statement cannot hide a type or function.
STATEMENT_MACRO = re.compile(r"\w+(?:\([^()]*\))?\s*do\s*\{[^{}]*\}\s*while\s*\(\s*0\s*\)")
# "(" stands for a whole parameter or argument list in a declaration's head.
INITIALIZERS = re.compile(r": \w+(?: :: \w+)* \((?: , \w+(?: :: \w+)* \()*")
CLOSE = {"(": ")", "[": "]", "{": "}"}


@dataclass
class Directive:
    start: int
    end: int
    keyword: str
    args: str


@dataclass
class Function:
    name: str
    start: int
    end: int
    params: str


@dataclass
class Member:
    name: str
    line: int
    comment: str
    start: int
    bits: bool = False              # a bit-field


@dataclass
class Type:
    kind: str
    name: str
    start: int
    end: int
    members: list[Member]


@dataclass
class Declaration:
    start: int
    words: list[str]
    function: Function | None = None
    external: str | None = None


def blank(text):
    return re.sub(r"[^\n]", " ", text)


class File:
    def __init__(self, path, text):
        self.path = path
        self.text = text
        self.source = path.startswith("src/")
        self.lines = [m.start() for m in re.finditer("\n", text)]
        self.comments = {}
        self.directives = []
        self.functions = []
        self.types = []
        self.decls = []
        self.macros = set()
        self.masked, self.code = self._mask()
        self.tokens = list(TOKEN.finditer(self.code))
        self.words = [t[0] for t in self.tokens]
        self.pairs = self._balance()
        self._scope(0, len(self.words), "")

    def line(self, pos):
        return bisect_right(self.lines, pos) + 1

    def fail(self, pos, why):
        raise ValueError(f"{self.path}:{self.line(pos)}: {why}")

    def _mask(self):
        chars = list(self.text)
        uncommented = chars.copy()
        for m in LEX.finditer(self.text):
            value = m[0]
            if value in ('"', "'", "/*"):
                self.fail(m.start(), "unterminated literal or comment")
            chars[m.start():m.end()] = blank(value)
            if value.startswith("/"):
                if value.startswith("//") and value.endswith("\\"):
                    self.fail(m.start(), "continued line comment")
                uncommented[m.start():m.end()] = blank(value)
                for n, part in enumerate(value.split("\n"), self.line(m.start())):
                    self.comments.setdefault(n, []).append((m.start(), part))
        self.uncommented = "".join(uncommented)
        masked = "".join(chars)
        # Keep directives in masked for the token bans, out of the C++ parser.
        for m in re.finditer(r"^[ \t]*#[ \t]*(\w+)((?:[^\n]*\\\n)*[^\n]*)", masked, re.M):
            keyword = m[1]
            args = m[2]
            if keyword == "include":
                args = self.uncommented[m.start(2):m.end()]
            if re.search(r"\w\\\n\w", args):
                self.fail(m.start(), "split preprocessor token")
            args = args.replace("\\\n", "").strip()
            if keyword == "define":
                if "##" in args or re.search(r"[{}]", args) and not STATEMENT_MACRO.fullmatch(args):
                    self.fail(m.start(), "cannot follow macro braces or token pasting")
                name = re.match(r"\w+", args)
                if name:
                    self.macros.add(name[0])
            self.directives.append(Directive(m.start(), m.end(), keyword, args))
            chars[m.start():m.end()] = blank(m[0])
        return masked, "".join(chars)

    def comment_above(self, pos):
        n = self.line(pos) - 1
        parts = []
        while n in self.comments:
            start = self.lines[n - 2] + 1 if n > 1 else 0
            if self.uncommented[start:self.lines[n - 1]].strip():
                break
            parts.append(" ".join(part for _, part in self.comments[n]))
            n -= 1
        return "\n".join(reversed(parts))

    def _balance(self):
        stack = []
        pairs = {}
        for i, word in enumerate(self.words):
            if word in ("template", "\\"):
                self.fail(self.tokens[i].start(), f"unsupported token {word}")
            if word in CLOSE:
                stack.append(i)
            elif word in CLOSE.values():
                if not stack or CLOSE[self.words[stack[-1]]] != word:
                    self.fail(self.tokens[i].start(), f"unbalanced {word}")
                pairs[stack.pop()] = i
        if stack:
            self.fail(self.tokens[stack[-1]].start(), "unclosed delimiter")
        return pairs

    def _scope(self, i, stop, prefix, owner=None):
        while i < stop:
            if self.words[i] == ";":
                i += 1
                continue
            if (owner and self.words[i] in {"public", "protected", "private"}
                    and self.words[i + 1] == ":"):
                i += 2
                continue
            start = self.tokens[i].start()
            head = []
            indices = []
            while i < stop and self.words[i] not in (";", "{"):
                head.append(self.words[i])
                indices.append(i)
                i = self.pairs.get(i, i) + 1
            if i == stop or not head:
                self.fail(start, "expected a plain declaration or definition")
            if "<" in head and ("=" not in head or head.index("<") < head.index("=")):
                self.fail(start, "unsupported template or operator")
            if self.words[i] == ";":
                self._statement(head, indices, start, i, prefix, owner)
                i += 1
                continue

            close = self.pairs[i]
            end = self.tokens[close].end()
            if head == ["extern"] and re.fullmatch(r'extern\s*"C"\s*',
                                                    self.uncommented[start:self.tokens[i].start()]):
                self._scope(i + 1, close, prefix)
            elif head[0] == "namespace" and len(head) <= 2:
                self._scope(i + 1, close, prefix + (head[1] + "::" if len(head) == 2 else ""))
            elif head[0] in TAGS and "(" not in head:
                if len(head) < 2 or not head[1].isidentifier() or (len(head) > 2 and head[2] != ":"):
                    self.fail(start, "expected a named type")
                if close + 1 >= stop or self.words[close + 1] != ";":
                    self.fail(start, "end the type with a separate semicolon")
                if not owner:
                    typ = Type(head[0], prefix + head[1], start, end, [])
                    self.types.append(typ)
                    if typ.kind != "enum":
                        self._scope(i + 1, close, typ.name + "::", typ)
                close += 1
            elif head[-1] == "=":
                if close + 1 >= stop or self.words[close + 1] != ";":
                    self.fail(start, "expected semicolon after initializer")
                self._statement(head, indices, start, close + 1, prefix, owner)
                close += 1
            else:
                function = self._function(head, indices, start, end, prefix)
                if not function:
                    self.fail(start, "cannot identify function definition")
                self.functions.append(function)
            i = close + 1

    def _function(self, head, indices, start, end, prefix):
        if "(" not in head or "=" in head[:head.index("(")]:
            return None
        p = head.index("(")
        if not p or not head[p - 1].isidentifier():
            self.fail(start, "unsupported function declarator")
        first = p - 1
        if first and head[first - 1] == "~":
            first -= 1
        while first >= 2 and head[first - 1] == "::":
            first -= 2
        name = prefix + "".join(head[first:p])
        parts = name.split("::")
        constructor = len(parts) > 1 and parts[-2] == parts[-1].lstrip("~")
        if not first and not constructor:
            self.fail(start, "macro or function without a return type")
        suffix = head[p + 1:]
        if constructor and "~" not in parts[-1] and INITIALIZERS.fullmatch(" ".join(suffix)):
            suffix = []
        if any(t not in ("const", "volatile", "=", "0") for t in suffix):
            self.fail(start, "unsupported function suffix or macro")
        opening = indices[p]
        params = self.words[opening + 1:self.pairs[opening]]
        return Function(name, start, end, " ".join(params))

    def _statement(self, head, indices, start, semi, prefix, owner):
        if head[0] in ASM | {"INCLUDE_ASM", "INCLUDE_RODATA"}:
            if head[-1] != "(" or head.count("(") != 1:
                self.fail(start, "unsupported assembly declaration")
            return
        if head[0] in ("typedef", "using", "friend") or (head[0] in TAGS and len(head) == 2):
            if not owner:
                self.decls.append(Declaration(start, head))
            return
        function = self._function(head, indices, start, self.tokens[semi].end(), prefix)
        if function:
            if not owner:
                self.decls.append(Declaration(start, head, function))
            return
        if "=" in head:
            head = head[:head.index("=")]
        if "," in head or len(head) < 2:
            self.fail(start, "use one plain declarator per statement")
        while head and head[-1] == "[":
            head.pop()
        bits = ":" in head
        if bits:
            if not owner or len(head) < 4 or head[-2] != ":":
                self.fail(start, "expected a named bit-field with a plain width")
            head = head[:-2]
        if not head or not head[-1].isidentifier():
            self.fail(start, "cannot identify declarator")
        if owner:
            if "static" not in head:
                line = self.line(self.tokens[semi].start())
                after = self.tokens[semi].end()
                comment = next((part for pos, part in self.comments.get(line, [])
                                if pos >= after and not self.text[after:pos].strip()), "")
                pos = self.tokens[indices[len(head) - 1]].start()
                owner.members.append(Member(head[-1], line, comment, pos, bits))
        else:
            external = prefix + head[-1] if "extern" in head else None
            self.decls.append(Declaration(start, head, external=external))


def scan(root=ROOT):
    files = [File(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"))
             for folder in ("src", "include") for path in sorted((root / folder).rglob("*"))
             if path.suffix.lower() in SOURCES | HEADERS and path.is_file()]
    macros = {name for file in files for name in file.macros}
    for file in files:
        for definition in file.functions + file.types:
            if any(name in macros for name in definition.name.split("::")):
                file.fail(definition.start, f"macro in definition of {definition.name}")
    return files


def report(check):
    try:
        problems = check(scan())
    except (OSError, ValueError) as error:
        problems = str(error).splitlines()
    for problem in problems:
        print(problem)
    print(f"{len(problems)} problems")
    return int(bool(problems))
