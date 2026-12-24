"""Read the call and return conventions in SN ee-gcc's final -dd dump."""
import re

from behaviour import Call, Interface, MODES

# The compiler prints the text of inline assembly as it is, line breaks included.
TOKEN = re.compile(r'(?P<comment>^[ \t]*;;.*)|"(?:[^"\\]|\\[\s\S])*"|[()"]|[^\s()"]+', re.MULTILINE)
HEADER = ";; Function "


class Form(list):
    def __init__(self, line):
        super().__init__()
        self.line = line

    @property
    def tag(self):
        return self[0] if self and isinstance(self[0], str) else ""

    def error(self, message):
        raise ValueError(f"dump line {self.line}: {message}")


def forms(lines):
    """Yield nested forms as they close, including calls inside sequences."""
    stack = []
    if not lines:
        return
    number = lines[0][0]
    text = "\n".join(line for _, line in lines)
    position = 0
    for match in TOKEN.finditer(text):
        number += text.count("\n", position, match.start())
        position = match.start()
        token = match[0]
        if match["comment"]:
            continue
        if token == '"':
            raise ValueError(f"dump line {number}: unterminated string")
        if token == "(":
            stack.append(Form(number))
        elif token == ")":
            if not stack:
                raise ValueError(f"dump line {number}: unexpected )")
            form = stack.pop()
            yield form
            if stack:
                stack[-1].append(form)
        elif stack:
            stack[-1].append(token)
        else:
            raise ValueError(f"dump line {number}: unexpected token {token}")
    if stack:
        stack[-1].error("unterminated RTL")


def tagged(form, name):
    return isinstance(form, Form) and form.tag == name


def constant(form):
    """A nonnegative const_int, printed in decimal and usually again in hex."""
    if (len(form) not in (2, 3) or not isinstance(form[1], str) or not form[1].isdigit()
            or len(form) == 3 and form[2] != f"[{int(form[1]):#x}]"):
        form.error("expected a nonnegative constant")
    return int(form[1])


def register(form, *, result=False):
    match = re.fullmatch(r"reg(?:/[a-z]+)*:(\w+)", form.tag)
    if (not match or len(form) != 3 or not isinstance(form[1], str)
            or not form[1].isdigit() or not isinstance(form[2], str)):
        form.error("expected hard register and mode")
    mode, reg = match[1], int(form[1])
    if mode not in MODES or not (32 <= reg < 64 if mode == "SF" else reg < 32):
        form.error(f"unsupported register {reg} or mode {mode}")
    if result and reg != (32 if mode == "SF" else 2):
        form.error(f"unknown result register {reg}")
    return reg, mode


def call_info(form):
    parts = [part for part in form if isinstance(part, Form)]
    if (len(parts) < 2 or form[-1] is not parts[-1]
            or any(p.tag != "nil" and not p.tag.startswith(("insn_list", "expr_list:"))
                   for p in parts[1:-1])):
        form.error("missing or unknown call pattern or argument list")
    pattern = parts[0]
    if pattern.tag in ("parallel[", "parallel"):
        items = [part for part in pattern if isinstance(part, Form)]
        if not items or any(item.tag != "clobber" for item in items[1:]):
            pattern.error("unknown parallel call")
        pattern = items[0]
    result = None
    if pattern.tag == "set":
        if len(pattern) != 3 or not all(isinstance(x, Form) for x in pattern[1:]):
            pattern.error("unknown call result")
        result = register(pattern[1], result=True)[1]
        pattern = pattern[2]
    if (pattern.tag != "call" or len(pattern) != 3 or not tagged(pattern[1], "mem:SI")
            or len(pattern[1]) < 2 or not tagged(pattern[2], "const_int")):
        pattern.error("unknown call pattern")
    size = constant(pattern[2])
    args = []
    usage = parts[-1]
    while usage.tag == "expr_list":
        if (len(usage) != 3 or not tagged(usage[1], "use") or len(usage[1]) != 2
                or not isinstance(usage[1][1], Form) or not isinstance(usage[2], Form)):
            usage.error("unknown argument use")
        args.append(register(usage[1][1]))
        usage = usage[2]
    if usage != ["nil"]:
        usage.error("unknown call argument list")
    return Call(tuple(args), size, result)


def read(text, functions):
    """The dump uses demangled headings. Pair sections in .text order."""
    sections = []
    for index, line in enumerate(text.splitlines(), 1):
        if line.startswith(HEADER):
            sections.append((index, []))
        elif sections:
            sections[-1][1].append((index, line))
        elif line.strip():
            raise ValueError(f"dump line {index}: missing Function header")
    if len(sections) != len(functions):
        line = sections[-1][0] if sections else 1
        raise ValueError(f"dump line {line}: {len(sections)} sections for {len(functions)} functions")
    interfaces = {}
    for name, (line, lines) in zip(functions, sections):
        calls = []
        result = None
        for form in forms(lines):
            if form.tag.startswith("call_insn"):
                if not re.fullmatch(r"call_insn(?:/[a-z]+)*(?::\w+)?", form.tag):
                    form.error("unknown call_insn")
                calls.append(call_info(form))
            elif form.tag == "use":
                if len(form) != 2 or not isinstance(form[1], Form):
                    form.error("unknown use")
                reg = form[1]
                if reg.tag.startswith("reg/i"):
                    mode = register(reg, result=True)[1]
                    if result and mode != result:
                        form.error("inconsistent return modes")
                    result = mode
                # A constant reads no register. The compiler emits a use of zero
                # after a void call at the end of a basic block, and structure
                # copies carry their size, alignment and variant this way.
                elif tagged(reg, "const_int"):
                    constant(reg)
                elif not reg.tag.startswith(("reg:", "reg/", "label_ref")):
                    reg.error("unknown use operand")
        interfaces[name] = Interface(tuple(calls), result, line)
    return interfaces
