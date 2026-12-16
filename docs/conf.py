# SPDX-License-Identifier: GPL-2.0-or-later
# Sphinx configuration. Build the HTML with `make` in this folder.
import re
import subprocess
from pathlib import Path

from docutils import nodes

project = "SpacemiT K3 free DDR PMU firmware"
author = "Thalles Campagnani"
copyright = "2026, Thalles Campagnani"
language = "en"

# sphinx_rtd_dark_mode adds a light/dark toggle button to the RTD theme;
# the choice is remembered by the browser.
extensions = [
    "sphinx_rtd_theme",
    "sphinx_rtd_dark_mode",
    "sphinx.ext.napoleon",
    "hawkmoth",
    "hawkmoth.ext.napoleon",
]
default_dark_mode = False
exclude_patterns = ["_build", ".venv", "README.md", "questions.md", "requirements.txt"]

# ---------------------------------------------------------------------------
# Hawkmoth: the "Firmware (Source)" pages are generated from the /** */
# documentation comments in src/ (Google style: Args:/Returns:, through
# napoleon), parsed with libclang. libclang has no ARC target, so the sources
# are parsed as freestanding GNU C11 for a 32-bit little-endian target
# (riscv32), with the include paths of src/pmu-fw.mk; the inline ARC assembly
# is not checked when parsing. The `libclang` wheel (requirements.txt) ships
# its own libclang.so; without it the system library is used, and
# LIBCLANG=/path/to/libclang.so overrides both.
# ---------------------------------------------------------------------------
import os

import clang.cindex

_wheel_lib = Path(clang.cindex.__file__).parent / "native" / "libclang.so"
for _lib in (os.environ.get("LIBCLANG"), str(_wheel_lib), "/usr/lib/libclang.so",
             "/usr/lib64/libclang.so"):
    if _lib and Path(_lib).exists():
        clang.cindex.Config.set_library_file(_lib)
        break

hawkmoth_root = str(Path(__file__).resolve().parent.parent / "src")
# The standard headers come from docs/clang-include/, never from the build
# machine's clang (versions disagree on the predefined macros).
hawkmoth_autoconf = []
hawkmoth_clang = [
    "-target", "riscv32-unknown-elf",
    "-std=gnu11",
    "-ffreestanding",
    "-nostdinc",
    f"-isystem{Path(__file__).resolve().parent / 'clang-include'}",
    f"-I{hawkmoth_root}",
    f"-I{hawkmoth_root}/gen",
]
hawkmoth_transform_default = "napoleon"   # Google-style comments


# ---------------------------------------------------------------------------
# Assembly sources: libclang cannot parse arch/start.S, so its /** */
# comments are extracted here, in the same Google style.
#
#   .. asm-autodoc:: arch/start.S   (path relative to src/)
#
# A comment followed by `.global NAME` or `NAME:` (possibly after a
# `.section` line) documents that entry point
# (shown as a C function); any other is text for the file.
# ---------------------------------------------------------------------------
_ASM_DOC = re.compile(r"/\*\*(?!/)(.*?)\*/", re.S)
_ASM_SYM = re.compile(r"^\s*(?:\.glob(?:a)?l\s+(\w+)|(\w+):)")


def _asm_comment_lines(body):
    out = []
    for ln in body.strip("\n").split("\n"):
        ln = ln.rstrip()
        ln = re.sub(r"^\s*\* ?", "", ln) if ln.lstrip().startswith("*") else ln.strip()
        out.append(ln)
    while out and not out[-1]:
        out.pop()
    while out and not out[0]:
        out.pop(0)
    return out


def _asm_entries(path):
    text = path.read_text()
    for m in _ASM_DOC.finditer(text):
        # the symbol may follow a `.section` line
        sym = None
        for rest in text[m.end():].lstrip("\n").split("\n", 3)[:3]:
            sym = _ASM_SYM.match(rest)
            if sym or not rest.lstrip().startswith(".section"):
                break
        lines = _asm_comment_lines(m.group(1))
        if not sym:
            yield None, lines
        else:
            yield f".. c:function:: void {sym.group(1) or sym.group(2)}(void)", lines


def _asm_setup(app):
    from docutils.parsers.rst import Directive
    from docutils.statemachine import StringList
    from sphinx.ext.napoleon.docstring import GoogleDocstring

    class AsmAutodoc(Directive):
        required_arguments = 1
        has_content = False

        def run(self):
            path = Path(hawkmoth_root) / self.arguments[0]
            env = self.state.document.settings.env
            env.note_dependency(str(path))
            rst = []
            for head, lines in _asm_entries(path):
                body = str(GoogleDocstring(lines, app.config)).split("\n")
                if head is None:
                    rst += body + [""]
                else:
                    rst += [head, ""] + ["   " + ln if ln else "" for ln in body] + [""]
            node = nodes.section()
            node.document = self.state.document
            self.state.nested_parse(StringList(rst, str(path)), 0, node)
            return node.children

    app.add_directive("asm-autodoc", AsmAutodoc)

# Read the Docs theme (same as docs.openmc.org)
html_theme = "sphinx_rtd_theme"
html_title = "SpacemiT K3 — free DDR PMU firmware"
html_show_sourcelink = False
html_theme_options = {
    "navigation_depth": 3,
    "collapse_navigation": False,
    "sticky_navigation": True,
    "prev_next_buttons_location": "both",
}
pygments_style = "sphinx"

# _static/tables.css: let table cells wrap (the theme keeps them on one line).
# _static/theme_persist.js: keep the light/dark choice across local files.
html_static_path = ["_static"]
html_css_files = ["tables.css"]
html_js_files = ["theme_persist.js"]

# ---------------------------------------------------------------------------
# Links to the repository and to the docsClean submodule on GitHub.
#
#   :dc:`12`                         docsClean/12 -> chapter 12 file
#   :dc:`appendix-phypara-order`     appendix file
#   :dc:`docsClean/ <README>`        explicit title
#   :lr:`001-probe-core-mailbox-rtc/mbox.txt`  file or directory in logsRefs/
#   :exp:`001`                       "exp 001" -> logsRefs/001-*/readme.md
# ---------------------------------------------------------------------------
REPO_URL = "https://github.com/NoBlobs/SpacemiT_K3_DDR"
REPO_BRANCH = "main"
DOCSCLEAN_URL = "https://github.com/NoBlobs-docsClean/SpacemiT_K3_DDR"

ROOT = Path(__file__).resolve().parent.parent

DOCSCLEAN_FILES = {
    "01": "01-system-architecture.md",
    "02": "02-addressing-and-access.md",
    "03": "03-ddrc-and-clock.md",
    "04": "04-parts-topologies-and-timings.md",
    "05": "05-message-block.md",
    "06": "06-full-initialization.md",
    "07": "07-training-behavior.md",
    "08": "08-mailbox-and-streaming.md",
    "09": "09-training-results.md",
    "10": "10-persistence-and-selection.md",
    "11": "11-quickboot.md",
    "12": "12-arc-execution-environment.md",
    "13": "13-firmware-behavioral-requirements.md",
    "14": "14-validation-and-current-status.md",
    "15": "15-open-questions.md",
    "16": "16-flash-build-and-recovery.md",
}


def _docsclean_commit():
    """Commit of docsClean pinned by this repository (gitlink), so links show
    exactly the revision the documentation was written against."""
    try:
        # index entry "160000 <sha> 0\tdocsClean" (works before and after commit)
        out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-s", "docsClean"],
                             capture_output=True, text=True, check=True)
        fields = out.stdout.split()
        if len(fields) >= 2 and fields[0] == "160000":
            return fields[1]
    except (OSError, subprocess.CalledProcessError):
        pass
    return "main"


DOCSCLEAN_REV = _docsclean_commit()
_TITLED = re.compile(r"^(.*?)\s*<(.*)>$", re.S)


def _split(text):
    m = _TITLED.match(text)
    return (m.group(1), m.group(2)) if m else (None, text)


def _link(rawtext, title, url):
    return [nodes.reference(rawtext, title, refuri=url)], []


def dc_role(name, rawtext, text, lineno, inliner, options=None, content=None):
    title, target = _split(text)
    target = target.strip()
    if target in ("", "/", "README"):
        url = f"{DOCSCLEAN_URL}/tree/{DOCSCLEAN_REV}"
        return _link(rawtext, title or "docsClean/", url)
    fname = DOCSCLEAN_FILES.get(target.zfill(2) if target.isdigit() else target)
    if fname is None:
        fname = target if target.endswith(".md") else target + ".md"
    url = f"{DOCSCLEAN_URL}/blob/{DOCSCLEAN_REV}/{fname}"
    return _link(rawtext, title or f"docsClean/{target}", url)


def lr_role(name, rawtext, text, lineno, inliner, options=None, content=None):
    title, target = _split(text)
    target = target.strip().strip("/")
    kind = "blob" if "." in target.rsplit("/", 1)[-1] else "tree"
    url = f"{REPO_URL}/{kind}/{REPO_BRANCH}/logsRefs/{target}"
    return _link(rawtext, title or f"logsRefs/{target}", url)


def exp_role(name, rawtext, text, lineno, inliner, options=None, content=None):
    title, num = _split(text)
    num = num.strip()
    matches = sorted((ROOT / "logsRefs").glob(f"{num}-*"))
    if not matches:
        msg = inliner.reporter.warning(f"no logsRefs/{num}-* experiment", line=lineno)
        return [nodes.literal(rawtext, f"exp {num}")], [msg]
    url = f"{REPO_URL}/blob/{REPO_BRANCH}/logsRefs/{matches[0].name}/readme.md"
    return _link(rawtext, title or f"exp {num}", url)


def setup(app):
    _asm_setup(app)
    app.add_role("dc", dc_role)
    app.add_role("lr", lr_role)
    app.add_role("exp", exp_role)
    return {"parallel_read_safe": True}
