"""Walk expressions in the unpreprocessed text from cxx_scan.

Keep source spans for diagnostics. Only group the operators the source rules
need. Statements, declarations and unrelated operators separate expressions.
"""
from dataclasses import dataclass
import re

# Consume floating tokens whole, including exponents with a sign.
TOKEN = re.compile(
    r"0[xX](?:[\da-fA-F]+\.?[\da-fA-F]*|\.[\da-fA-F]+)[pP][+-]?\d+[fFlL]?"
    r"|(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?[fFlL]?|\d+[eE][+-]?\d+[fFlL]?"
    r"|\w+|::|->|[+*/%&^|-]=|\+\+|--|<<|>>|&&|\|\||==|!=|<=|>=|\S")
INTEGER = re.compile(r"(0[xX][\da-fA-F]+|0[0-7]*|[1-9]\d*)[uUlL]*")
DEFINE = re.compile(r"\s*#\s*define\s+(\w+)(?:\(([^)]*)\))?")
NAMED = {"reinterpret_cast", "static_cast", "const_cast"}
INTEGERS = {"unsigned", "signed", "int", "long", "short", "char", "bool", "wchar_t"}
PRECEDENCE = {op: n for n, group in enumerate((
    "||", "&&", "|", "^", "&", "== !=", "< > <= >=", "<< >>", "+ -", "* / %"
), 1) for op in group.split()}
UNARY = {"&", "*", "+", "-", "~", "!", "++", "--", "sizeof"}


def integer(word):
    m = INTEGER.fullmatch(word)
    if m:
        return int(m[1], 8 if m[1].startswith("0") and m[1].isdigit() else 0)
    return None


def macros(file):
    for d in file.directives:
        if d.keyword == "define":
            text = file.masked[d.start:d.end].replace("\\\n", "  ")
            m = DEFINE.match(text)
            if m:
                yield m[1], m[2], d.start + m.end(), d.end


@dataclass
class Expr:
    op: str
    start: int
    end: int
    args: tuple = ()
    target: str = ""


class Parser:
    def __init__(self, text, start=0, end=None):
        self.tokens = list(TOKEN.finditer(text, start, len(text) if end is None else end))
        self.i = 0

    def word(self):
        return self.tokens[self.i][0] if self.i < len(self.tokens) else ""

    def many(self, close=""):
        while self.word() and self.word() != close:
            yield self.expression()
        if self.word():
            self.i += 1

    def function_pointer(self, i):
        """Return the position after `(*)(...)` at i and its stars, or None."""
        words = [t[0] for t in self.tokens[i:]]
        count = 1
        while words[count:count + 1] == ["*"]:
            count += 1
        if count == 1 or words[count:count + 2] != [")", "("]:
            return None
        depth = 0
        for n in range(count + 1, len(words)):
            depth += (words[n] == "(") - (words[n] == ")")
            if not depth:
                return i + n + 1, words[1:count]
        return None

    def cast(self, first):
        named = first in NAMED
        if named and self.word() != "<":
            return None
        i = self.i + int(named)
        words = []
        while i < len(self.tokens):
            word = self.tokens[i][0]
            if not word.isidentifier() and word not in ("::", "*", "&"):
                if word == "(" and words and (found := self.function_pointer(i)):
                    i, stars = found
                    words += ["()", *stars]
                break
            if word not in ("const", "volatile", "struct", "class"):
                words.append(word)
            i += 1
        if not words or i >= len(self.tokens) or self.tokens[i][0] != (">" if named else ")"):
            return None
        if named:
            if i + 1 >= len(self.tokens) or self.tokens[i + 1][0] != "(":
                return None
        elif words[-1] not in ("*", "&") and not set(words) <= INTEGERS | {"float", "double"}:
            # (Word)p is a cast even without a typedef table. Leave (i)
            # followed by an operator as a parenthesised expression.
            if i + 1 >= len(self.tokens) or not self.tokens[i + 1][0].isidentifier():
                return None
        self.i = i + 1
        return "".join(words)

    def expression(self, minimum=1):
        token = self.tokens[self.i]
        self.i += 1
        word, start = token[0], token.start()
        target = self.cast(word) if word == "(" or word in NAMED else None
        if target and word in NAMED:
            self.i += 1
            args = tuple(self.many(")"))
            left = Expr("cast", start, self.tokens[self.i - 1].end(), args, target)
        elif target and self.word() and self.word() not in (")", "]", ";", ","):
            arg = self.expression(len(PRECEDENCE) + 1)
            left = Expr("cast", start, arg.end, (arg,), target)
        elif word in ("if", "while", "for", "switch") and self.word() == "(":
            # A following parenthesis starts the body, not a call on the condition.
            self.i += 1
            args = tuple(self.many(")"))
            return Expr("condition", start, self.tokens[self.i - 1].end(), args)
        elif word == "(" and not target:
            args = tuple(self.many(")"))
            left = Expr("group", start, self.tokens[self.i - 1].end(), args)
        elif word in UNARY and self.word() and self.word() not in (")", "]", ";", ","):
            if word == "sizeof" and self.word() == "(":
                self.i += 1
                args = tuple(self.many(")"))
                left = Expr("sizeof", start, self.tokens[self.i - 1].end(), args)
            else:
                arg = self.expression(len(PRECEDENCE) + 1)
                left = Expr("unary" + word, start, arg.end, (arg,))
        elif word.isidentifier() or word[0].isdigit() or word.startswith("."):
            left = Expr(word, start, token.end())
            if word in ("return", "else", "case", "throw", "do"):
                return left
        else:
            return Expr("", start, token.end())

        while self.word():
            op = self.word()
            if op in ("[", "("):
                self.i += 1
                args = tuple(self.many("]" if op == "[" else ")"))
                left = Expr("index" if op == "[" else "call", start,
                            self.tokens[self.i - 1].end(), (left, *args))
            elif op in ("->", ".", "::") and self.i + 1 < len(self.tokens):
                member = self.tokens[self.i + 1]
                self.i += 2
                right = Expr(member[0], member.start(), member.end())
                left = Expr(op, start, member.end(), (left, right))
            elif op in ("++", "--"):
                self.i += 1
                left = Expr("postfix", start, self.tokens[self.i - 1].end(), (left,))
            elif PRECEDENCE.get(op, 0) >= minimum and self.i + 1 < len(self.tokens):
                if self.tokens[self.i + 1][0] in (")", "]", ";", ",", "="):
                    break
                self.i += 1
                right = self.expression(PRECEDENCE[op] + 1)
                left = Expr(op, start, right.end, (left, right))
            else:
                break
        return left
