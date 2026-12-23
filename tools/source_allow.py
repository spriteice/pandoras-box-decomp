"""Validate and account for permissions scoped to a C++ file or function."""
import tomllib


def load(path):
    with path.open("rb") as stream:
        config = tomllib.load(stream)
    if config.keys() - {"allow"}:
        raise ValueError(f"{path.name}: expected [[allow]]")
    return config.get("allow", [])


def nonempty(value):
    return isinstance(value, str) and value.strip()


class Permissions:
    def __init__(self, path, entries, field, valid, *, multiple=False):
        self.name = path.name
        self.allowed = set()
        self.used = set()
        if not isinstance(entries, list):
            raise ValueError(f"{self.name}: expected [[allow]]")
        for index, row in enumerate(entries, 1):
            error = f"{self.name}: invalid or duplicate allow entry {index}"
            if not isinstance(row, dict):
                raise ValueError(error)
            scope = "scope" if "scope" in row else "function"
            if (set(row) != {"file", field, "why", scope}
                    or not all(nonempty(row[k]) for k in ("file", "why", scope))
                    or (scope == "scope" and row[scope] != "file")):
                raise ValueError(error)
            values = row[field] if multiple else [row[field]]
            if not isinstance(values, list) or not values:
                raise ValueError(error)
            for value in values:
                key = row["file"], row.get("function"), value
                if not valid(value) or key in self.allowed:
                    raise ValueError(error)
                self.allowed.add(key)

    def check(self, file, pos, value, problems, message=None):
        name = next((f.name for f in file.functions if f.start <= pos < f.end), None)
        key = file.path, name, value
        self.used.add(key)
        if key not in self.allowed:
            reason = message or f"{value} needs an {self.name} entry"
            problems.append(f"{file.path}:{file.line(pos)}: {name or 'file scope'}: {reason}")

    def unused(self):
        return [f"{path}: {name or 'file scope'}: unused {value} entry in {self.name}"
                for path, name, value in sorted(self.allowed - self.used, key=str)]
