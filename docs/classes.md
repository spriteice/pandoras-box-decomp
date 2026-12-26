# Classes from vtables

After a [clean split](build.md#extract-and-split), run one command at a time
from the worktree root.

```sh
sh tools/limit.sh python3 tools/classes.py
sh tools/limit.sh python3 tools/classes.py --show NAME_OR_0xADDRESS
sh tools/limit.sh python3 tools/classes.py --check
sh tools/limit.sh python3 tools/classes.py --write
```

The tool builds the [reference map](refmap.md) in memory, keeping the
instructions for register tracking. It needs the verified executable and
the split. It writes `build/classes/classes.txt` and `classes.json`. Use
`--verbose` for all blocks on stdout or `--show` for one name or vtable
address, including a secondary. The JSON has the executable digest,
`classes`, `unassigned` secondary tables and `problems`. Findings are
reported even on success. Input errors and catalogue differences under
`--check` give exit status 1.

## Layout

SN ee-gcc 2.95.3 build 136 with `-Os -G0 -fno-exceptions` uses eight-byte
slots. Each holds a signed short adjustment to this, a signed short index
and a function pointer, in that order. A multiple-inheritance probe has
a primary and a secondary table. The latter carries the negative subobject
offset in the RTTI and method slots. The index is zero throughout.

Slot zero holds the RTTI pointer. The probe has a type function there by
default. The executable has null pointers in that position, consistent
with `-fno-rtti`. One or more methods follow, starting at slot one. Pure
virtuals point to a runtime function. Exactly one all-zero slot terminates
the table. **Slot counts include methods only.** A zero RTTI pointer
following a terminator starts a new candidate even within one splat
label. Inconsistent adjustments, missing methods and bad terminators are
findings. Two tables inside labels have no observed installer. An extra
zero slot at the end of the block has no methods and stays outside the
last class.

## Reading the installers

The analysis follows address formation, register copies and constant
offsets to word stores. Each installer records its function, store site,
base register, signed immediate, role and one-based order by instruction
address in that function. Order describes the listing. Branch alternatives
can share a store site. The analysis follows direct branches, loops and
refmap's switch targets, keeps separate paths for distinct live vtable
addresses and drops other register facts on disagreement. A call sees
its delay instruction's effects, then clobbers volatile registers and
introduces a distinct result in the return register. Branch-likely delay
instructions run only on the taken path.

The roles follow a probe with a data member before the first virtual,
a pure virtual, a virtual destructor, a second base and a factory.

- A constructor returns its incoming this pointer, sometimes copying it
  into the return register in the return delay slot. The probe stores the
  first vptr after the member. An out-of-line base constructor runs before
  the derived store.
- A destructor installs a table containing itself or tests bit zero of
  the second argument (`__in_chrg`) to skip a call taking this. The call
  may take a pool first or adjust this back to an allocation header.
  Some bodies forward this and the flag to a destructor that performs
  the test. The derived store comes first when present.
- In a second probe the implicit derived destructor only installed the
  base table before running the inlined cleanup. A virtual override of
  an identified destructor that stores its base table on this also
  counts as a destructor. When the destructor belongs to one primary
  table and first installs a different one, that store gives evidence
  for the base and vptr offset, even without a direct derived store.
- For either role, the tool uses the first primary vptr by offset on
  unadjusted this, and records adjusted tables separately. A factory
  installing on an allocation, a stack object, a member store and an
  unrecognised body get `other`. One function can have several roles.

These are static observations. The tool does not follow spills, arbitrary
memory aliases or indirect call targets. It reports references lacking
a traced store. An unknown offset or size prints as `unknown` and is
null in JSON. The per-store displacement can include a stack frame or
an enclosing object. For class offsets the tool uses direct stores or
a matching constructor call on the object, falling back to a consistent
literal displacement outside the stack.

## Inheritance and sizes

Successive installs at the same offset of the same object give base then
derived, reversed for destruction. A call on this contributes the called
constructor's last primary store or the destructor's first. A factory
can expose the same sequence on a particular call result. A constructor
on a member or global followed by a matching direct store also gives a
base. Stack cleanup can restore a base after construction, so stack
calls supply offsets only.

Every proposed base must fit in the derived slot count. An unchanged
function at the same index is inherited. A different one is a possible
override. New slots follow the base slots. A shared method alone cannot
establish a base. `base_evidence` lists all proposals and their witnesses.
If one proposal is an ancestor of another, only the nearer one is a
direct base. Incomparable proposals, cycles and short layouts are reported
and the base stays unset. A root means no base established by these rules.
Depth counts edges.

A secondary joins a primary only when an installer places both on this.
Three have unique owners. One constructor installs only an adjusted table
on a subobject. Its caller constructs array elements, so the enclosing
object's table cannot identify a primary for the element. See `unassigned`.

The factory probe passes a constant byte count to `__builtin_new` and
passes the result to the constructor as this. [class_calls.toml](../config/class_calls.toml)
identifies the game's heap wrappers, heap allocator and pool path. A pool
request counts only when its selector result reaches the pool allocator.
The tool associates the requested bytes with the final primary install,
including inlined construction. An adjusted member store alone cannot
size an object. The reports list allocation sites. Conflicting sizes
remain unknown. Requested sizes exclude allocator rounding.

## Catalogue and evidence

[classes.toml](../config/classes.toml) contains one `[[class]]` per primary
in address order. `vtable` is its integer address. `name` is an identifier.
A placeholder is `Class_` followed by the primary address in eight uppercase
hex digits, giving a length of 14 in a GCC 2.95 vtable symbol. Optional
`base` names another entry. Optional `secondary` lists addresses. Optional
`registered` records the type name the object registers itself under.
`--write` regenerates the relationships and keeps names, evidence and
registered names by primary address. Review the diff. Edit only names,
evidence and registered names, keeping base references consistent.

A name other than a placeholder needs `evidence`, and so does a
registered name. The disc-free tests check the format, unique names and
addresses, evidence, defined bases and absence of cycles. On the PC,
`--check` rebuilds the catalogue and checks each citation against the
observed calls or symbols.

- **Class names.** `Second-hand CLASS__METHOD in config/symbol_addrs.txt`
  names the class only when the method is one of its installers or a slot
  it overrides or adds. An inherited slot names a base, so it does not
  count. A method built from source has its compiled name in that file, so
  its second-hand name is cited as `Second-hand CLASS__METHOD at ADDRESS`.
  Second-hand names are unchecked (see the comment in
  `config/symbol_addrs.txt`).
- **Registered names.** `registered = { name = "...", evidence = "..." }`
  with evidence `Registered type, string ADDRESS passed to ADDRESS at
  ADDRESS` (string, callee, call site). The callee must be listed under
  `[[registration]]` in [class_calls.toml](../config/class_calls.toml)
  with the argument that carries the string and a `why`, and the call must
  pass the object whose vtable the installer stores. A registered name is
  what the game calls the type at run time. It is a lead for the C++ class
  name, not the class name, so the class keeps its placeholder until
  something shows the C++ spelling.

The reports keep other string arguments and named methods as leads. A
format string, asset name or name passed to an unrelated call in the same
installer is not evidence.
