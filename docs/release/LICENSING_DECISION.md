# Licensing Decision

**Status:** decided: the GNU Lesser General Public License, version 3 (the
owner, 2026-12-07; RES-REL-002, ADR-000229 second addendum,
REQ-CHAT-20261207-001). It replaces the MIT License, the decision of
2026-11-28 (REQ-CHAT-20261128-181). The options below are kept as the record of
what was weighed. The component-by-component audit is `LICENSE_AUDIT.md`.

## Where things stand

- **The GNU LGPL, version 3.** Resonant's own code is under the GNU Lesser
  General Public License, version 3 (`LGPL-3.0-only`):
  - the repository's `NOTICE` applies it (the copyright line, the version, no
    warranty);
  - `LICENSE` is its text, and `licenses/GPL-3.0.txt` the text of the GNU
    General Public License, which it incorporates;
  - the package's `LICENSE` is the notice and the whole text (from
    `tools/release/LICENSE.txt`), with the GPL in `licenses/common/GPL-3`.
- **Versions published before 2026-12-07** were under the MIT License. Whoever
  received one keeps it under that licence: a licence that was granted is not
  withdrawn by a later one.
- **No component constrains the choice.** No bundled component requires a
  particular licence for Resonant: no GPL-only library is linked or shipped.
  GNU Readline and gdbm are left out of the bundled Python for that reason.
- **One open point: the static CUDA runtime** (see *Decision*, "Open point").
- **Third-party obligations are independent of the choice:**
  - LGPL libraries (Qt and fifteen others) are shipped as unmodified,
    replaceable shared libraries;
  - the GPL with the GCC runtime exception (libgomp);
  - MPL-2.0 (Eigen, unmodified);
  - Apache-2.0, BSD, MIT and similar licences, with notices;
  - Attachment A of the CUDA EULA (the static runtime).

## The choices

| Option | What others may do | Commercial distribution by the owner | Consequences |
|---|---|---|---|
| All rights reserved (proprietary) | use only under a separate agreement | free to sell, license per customer | no outside contributions without agreements; the LGPL obligations still apply to the bundled libraries |
| Permissive (MIT, BSD-3-Clause, Apache-2.0) | use, change, redistribute, also in closed products | allowed; competitors may do the same | Apache-2.0 adds a patent grant and a NOTICE file; MIT and BSD are shortest |
| Weak copyleft (MPL-2.0, LGPL-3.0) | use in any product; changes to Resonant's own files stay open | allowed | MPL works per file; LGPL-3.0 requires that users can replace the library (the application is one program, so it acts much like the GPL here) |
| Strong copyleft (GPL-3.0) | use and redistribute only under the GPL | allowed, but recipients get the source and the same freedoms | compatible with the LGPL, MPL-2.0 and Apache-2.0 components; the statically linked CUDA runtime is proprietary, and whether the GPL's system-library exception covers it needs a legal check |
| Network copyleft (AGPL-3.0) | as GPL, also for use over a network | as GPL | matters only if Resonant is offered as a service |
| Dual licensing (GPL or AGPL, plus commercial) | the open licence, or a paid one | the owner sells exceptions | needs a contributor licence agreement for outside contributions |

Two cautions:
- With a GPL-family licence, the statically linked CUDA runtime is the one
  component that needs a legal check. An alternative is a build without CUDA.
- With a proprietary licence, the Python wheels and the bundled interpreter
  stay under their own licences, which allow it.

## What every release must do (any option)

1. **LGPL corresponding source.** Publish the source packages of the LGPL
   components next to the ZIP, one per name and version in
   `THIRD_PARTY_NOTICES.txt` (`apt-get source <package>=<version>`). The
   alternatives are a written offer valid for three years (LGPL-2.1 section 6)
   or clear directions to a server that keeps the sources available
   (LGPL-3.0). A pointer to Ubuntu's archive alone may not suffice.
2. **Replaceability.** Keep the LGPL libraries as separate, unmodified shared
   libraries with relative search paths, and never link them statically. The
   package tooling already does this.
3. **Notices.** Ship `THIRD_PARTY_NOTICES.txt`, the licence texts in `licenses/`,
   the Cyrus SASL attribution and Attachment A of the CUDA EULA.
   `tools/release/validate_licenses.py` checks them.
4. **Resonant's own notice.** Ship the chosen licence text as `LICENSE`, with a
   copyright line naming the owner and the year. Under Apache-2.0, also ship
   a `NOTICE`.
5. **Source availability of Resonant.** Only the copyleft options require it.
   The source of the exact release tag must then be available to every
   recipient of the binaries.

## Recording the decision

The owner states the option (and, for dual licensing, the commercial terms'
contact). The decision is then recorded:
- here, under *Decision*;
- in an addendum to ADR-000229;
- in `LICENSE` (and, for a licence that is applied by a notice, `NOTICE`),
  with the release tooling's template updated.

No release is published before this section is filled in.

## Decision

**The GNU Lesser General Public License, version 3**, decided by the owner on
2026-12-07 ("we're going to make this LGPL license", REQ-CHAT-20261207-001).
It replaces the MIT License (below, *The decision of 2026-11-28*).

### What the owner stated and what was filled in

The owner named the licence: the LGPL. Two things were not stated and are
recorded as follows. The owner can change either with a word.

| Point | Recorded | Why |
|---|---|---|
| Version | version 3 | the current version of the LGPL, and the one Qt itself is under |
| Later versions | version 3 only (`LGPL-3.0-only`), not "or any later version" | the narrower grant: it can be widened at any time, while "or any later version", once published, cannot be taken back |

To allow later versions, the sentence "version 3" becomes "either version 3 of
the License, or (at your option) any later version" in `NOTICE` and
`tools/release/LICENSE.txt`, and the identifier `LGPL-3.0-or-later`.

### What it allows and requires

- **Anyone may** use Resonant, study it, change it and pass it on.
- **A changed Resonant that is passed on** stays under the LGPL (or the GPL),
  with its source.
- **A program of someone else's that uses Resonant** (links its libraries,
  loads its Python package, drives it through its automation interface) may be
  under terms of its author's choice. The conditions are the LGPL's section 4:
  the user must be able to replace Resonant with a changed version, and gets
  the notices and both licence texts.
- **The owner** is not bound by a licence the owner grants: selling Resonant,
  or licensing it to someone on other terms, stays possible for as long as the
  code is the owner's (a contribution by someone else would need that
  person's agreement).
- **No warranty**, as under the MIT License.

### What it means for a release, against the list above

1. **LGPL corresponding source of the bundled libraries:** unchanged. It is
   required for them whatever Resonant's licence is.
2. **Replaceability:** unchanged.
3. **Notices:** unchanged. `THIRD_PARTY_NOTICES.txt`, `licenses/`, the
   Cyrus SASL attribution and Attachment A of the CUDA EULA ship as before.
4. **Resonant's own notice:** `Copyright (C) 2026 the Resonant authors`, under
   the GNU LGPL, version 3.
   - In the repository: `NOTICE` (the notice and what it covers), `LICENSE`
     (the LGPL's text, alone, so that it is recognized as what it is) and
     `licenses/GPL-3.0.txt` (the GPL's text). The files carry no notice of
     their own; `NOTICE` applies to all of them except `third_party/` and a
     file that states another origin for itself.
   - In the package: `LICENSE` and `licenses/application/LICENSE` (the notice
     followed by the whole text), and `licenses/common/GPL-3`.
     `tools/release/validate_licenses.py` refuses a package whose licence is
     incomplete, still the MIT text, or without the GPL beside it.
   - In the programs: the About dialogs of Resonant and LumaForge name the
     licence, the copyright holder and where the texts are.
   - The owner may name a specific copyright holder in that line at any time.
5. **Source availability of Resonant:** now required. Everyone who receives
   the binaries must be able to get the source of exactly that version:
   - a release is published from a tag of the public repository, on the same
     page as the ZIP (the GPL's section 6 d: the same place, no extra charge);
   - the package's `VERSION` names the commit it was built from, and its
     `LICENSE` names the repository;
   - a ZIP built from uncommitted changes is never published
     (`DEPLOYMENT.md`), so the tag's source is the package's source.

### Compatibility

- **Compiled into Resonant's programs:**
  - nlohmann/json and stb (MIT), pybind11 (BSD-3-Clause): permissive, with
    their notices;
  - Eigen (MPL-2.0, unmodified headers): the MPL allows the larger work to be
    under the LGPL, and Eigen's files stay under the MPL.
- **Separate shared libraries** (Qt and the other LGPL libraries, the
  BSD, MIT and Apache-2.0 ones, libgomp under the GPL with the GCC runtime
  exception): their terms and Resonant's do not touch each other.
- **Open point: the static CUDA runtime.** `libcudart_static` is NVIDIA's,
  under the CUDA EULA (Attachment A allows passing it on inside an
  application), and it is linked statically into the programs.
  - The owner may publish that combination: the LGPL binds those who receive
    Resonant, not the owner.
  - Someone who passes the package on is bound by the LGPL, which asks for what
    a user needs to rebuild the programs with a changed Resonant. The CUDA
    runtime is not Resonant's to grant that for. This is the legal check that
    this document named for the GPL family before the decision.
  - Ways to close it, each the owner's choice: an additional permission for
    the CUDA runtime beside the licence (the GPL's section 7 provides for
    one); a release built without CUDA; or the CUDA runtime as a shared
    library, if its licence allows passing that file on.
  - Until then the release is published as built, with this point stated in
    its notes. This is a description of the licences, not legal advice.

Publication still needs the `package` lane to pass on the exact ZIP, and the
LGPL sources next to it (`DEPLOYMENT.md`).

## The decision of 2026-11-28 (replaced)

**The MIT License**, decided by the owner on 2026-11-28 ("License is MIT.
record that", REQ-CHAT-20261128-181). Kept as the record of what applied to
the versions published until 2026-12-07.

What it meant for a release, against the list above:
1. **LGPL corresponding source:** unchanged. It is required for the bundled
   LGPL libraries, whatever Resonant's licence is.
2. **Replaceability:** unchanged.
3. **Notices:** unchanged. `THIRD_PARTY_NOTICES.txt`, `licenses/`, the
   Cyrus SASL attribution and Attachment A of the CUDA EULA ship as before.
4. **Resonant's own notice:** the MIT text with `Copyright (c) 2026 the
   Resonant authors`.
   - It was the repository's `LICENSE`, and `tools/release/LICENSE.txt` put
     it into the package as `LICENSE` and `licenses/application/LICENSE`.
5. **Source availability of Resonant:** not required by MIT. The source is
   public in the project's repository all the same.

Compatibility:
- MIT is compatible with every bundled component's licence: LGPL-2.1 and
  LGPL-3.0 (shared and replaceable), MPL-2.0, GPL with the GCC runtime
  exception, Apache-2.0, BSD, and the CUDA runtime's Attachment A.
- The legal check that a GPL-family licence needs for the static CUDA runtime
  did not arise under it.
