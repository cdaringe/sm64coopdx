import os
import re
import sys


DIRECTORIES = [
    "actors",
    "bin",
    "levels",
]

FILE_EXTENSIONS = [
    ".c",
    ".h",
]

ACTOR_SOURCE_RE = re.compile(r'^#include\s+"([^"]+)"')
ACTOR_DEFINE_RE = re.compile(r"^#define\s+([A-Za-z_][A-Za-z0-9_]*)(?:\s+([A-Za-z_][A-Za-z0-9_]*))?\s*$")
ACTOR_UNDEF_RE = re.compile(r"^#undef\s+([A-Za-z_][A-Za-z0-9_]*)\s*$")
ACTOR_IFDEF_RE = re.compile(r"^#ifdef\s+([A-Za-z_][A-Za-z0-9_]*)\s*$")
ACTOR_IFNDEF_RE = re.compile(r"^#ifndef\s+([A-Za-z_][A-Za-z0-9_]*)\s*$")

CUSTOM_DEFINED = [
    "dl_billboard_num3_0",
    "dl_billboard_num3_1",
    "dl_billboard_num3_2",
    "dl_billboard_num3_3",
    "dl_billboard_num3_4",
    "dl_billboard_num3_5",
    "dl_billboard_num3_6",
    "dl_billboard_num3_7",
    "dl_billboard_num3_8",
    "dl_billboard_num3_9",
    "dl_billboard_num3_0x",
    "dl_billboard_num3_1x",
    "dl_billboard_num3_2x",
    "dl_billboard_num3_3x",
    "dl_billboard_num3_4x",
    "dl_billboard_num3_5x",
    "dl_billboard_num3_6x",
    "dl_billboard_num3_7x",
    "dl_billboard_num3_8x",
    "dl_billboard_num3_9x",
    "dl_billboard_num3_x0",
    "dl_billboard_num3_x1",
    "dl_billboard_num3_x2",
    "dl_billboard_num3_x3",
    "dl_billboard_num3_x4",
    "dl_billboard_num3_x5",
    "dl_billboard_num3_x6",
    "dl_billboard_num3_x7",
    "dl_billboard_num3_x8",
    "dl_billboard_num3_x9",
    "dl_billboard_num3_0xx",
    "dl_billboard_num3_1xx",
    "dl_billboard_num3_2xx",
    "dl_billboard_num3_3xx",
    "dl_billboard_num3_4xx",
    "dl_billboard_num3_5xx",
    "dl_billboard_num3_6xx",
    "dl_billboard_num3_7xx",
    "dl_billboard_num3_8xx",
    "dl_billboard_num3_9xx",
    "dl_billboard_num3_x0x",
    "dl_billboard_num3_x1x",
    "dl_billboard_num3_x2x",
    "dl_billboard_num3_x3x",
    "dl_billboard_num3_x4x",
    "dl_billboard_num3_x5x",
    "dl_billboard_num3_x6x",
    "dl_billboard_num3_x7x",
    "dl_billboard_num3_x8x",
    "dl_billboard_num3_x9x",
    "dl_billboard_num3_xx0",
    "dl_billboard_num3_xx1",
    "dl_billboard_num3_xx2",
    "dl_billboard_num3_xx3",
    "dl_billboard_num3_xx4",
    "dl_billboard_num3_xx5",
    "dl_billboard_num3_xx6",
    "dl_billboard_num3_xx7",
    "dl_billboard_num3_xx8",
    "dl_billboard_num3_xx9",
]


def record_lines(filepath, lines, pattern, display_lists, display_list_declarations,
                 macros=None, verbose=False):
    display_lists_in_file = []
    ignore = False
    in_block_comment = False
    for original_line in lines:
        line = original_line
        if in_block_comment:
            if "*/" not in line:
                continue
            line = line.split("*/", 1)[1]
            in_block_comment = False
        while "/*" in line:
            before, after = line.split("/*", 1)
            if "*/" in after:
                line = before + after.split("*/", 1)[1]
            else:
                line = before
                in_block_comment = True
                break
        line = line.split("//", 1)[0]
        if ("#ifdef VERSION_EU" in line or
            "#ifdef VERSION_SH" in line or
            "#ifdef VERSION_JP" in line):
            ignore = True
        if "#endif" in line:
            ignore = False
        if ignore:
            continue
        if "extern" in line and "Gfx" in line and "*" not in line and "#" not in line:
            identifiers = pattern.sub(" ", line).split()
            if "Gfx" in identifiers:
                index_gfx = identifiers.index("Gfx")
                name = identifiers[index_gfx + 1]
                is_const = "const" in identifiers[:index_gfx]
                display_list_declarations[name] = display_list_declarations.get(name, False) or is_const
        if "Gfx" in line and "*" not in line and "static " not in line and "extern" not in line and "#" not in line:
            identifiers = pattern.sub(" ", line).split()
            if "Gfx" not in identifiers:
                continue
            index_gfx = identifiers.index("Gfx")
            name = identifiers[index_gfx + 1]
            if macros is not None:
                name = macros.get(name, name)
            macro = "DISPLAY_LIST_CONST" if "const" in identifiers[:index_gfx] else "DISPLAY_LIST_MUTABLE"
            if name not in display_lists:
                display_lists[name] = macro
                display_lists_in_file.append(name)
    if verbose and display_lists_in_file:
        print("%s\n    %s" % (filepath, "\n    ".join(display_lists_in_file)))


def scan_actor_source(filepath, pattern, display_lists, display_list_declarations,
                      macros, include_stack, verbose):
    filepath = os.path.normpath(filepath)
    if filepath in include_stack or not os.path.isfile(filepath):
        return
    include_stack.add(filepath)
    with open(filepath, "r", encoding="utf-8", errors="ignore") as f:
        lines = f.readlines()

    conditions = []
    in_block_comment = False
    for original_line in lines:
        line = original_line
        if in_block_comment:
            if "*/" not in line:
                continue
            line = line.split("*/", 1)[1]
            in_block_comment = False
        while "/*" in line:
            before, after = line.split("/*", 1)
            if "*/" in after:
                line = before + after.split("*/", 1)[1]
            else:
                line = before
                in_block_comment = True
                break
        line = line.split("//", 1)[0]
        stripped = line.strip()
        ifdef = ACTOR_IFDEF_RE.match(stripped)
        if ifdef:
            conditions.append(ifdef.group(1) in macros)
            continue
        ifndef = ACTOR_IFNDEF_RE.match(stripped)
        if ifndef:
            conditions.append(ifndef.group(1) not in macros)
            continue
        if stripped == "#else" and conditions:
            conditions[-1] = not conditions[-1]
            continue
        if stripped.startswith("#endif") and conditions:
            conditions.pop()
            continue
        if False in conditions:
            continue
        define = ACTOR_DEFINE_RE.match(stripped)
        if define:
            value = define.group(2)
            macros[define.group(1)] = macros.get(value, value) if value else None
            continue
        undef = ACTOR_UNDEF_RE.match(stripped)
        if undef:
            macros.pop(undef.group(1), None)
            continue
        include = ACTOR_SOURCE_RE.match(stripped)
        if include:
            include_name = include.group(1)
            candidates = [
                os.path.join(os.path.dirname(filepath), include_name),
                os.path.join("actors", include_name),
            ]
            for candidate in candidates:
                if os.path.isfile(candidate):
                    scan_actor_source(candidate, pattern, display_lists,
                                      display_list_declarations, macros,
                                      include_stack, verbose)
                    break
            continue
        record_lines(filepath, [line], pattern, display_lists,
                     display_list_declarations, macros, verbose)
    include_stack.remove(filepath)


def main():
    verbose = len(sys.argv) > 1 and (sys.argv[1] == "-v" or sys.argv[1] == "--verbose")
    pattern = re.compile(r"[\W]+")
    display_lists = {}
    display_list_declarations = {}

    # Actor fragments are frequently included through symbol-renaming wrappers.
    # Follow the compiled translation units so the catalog sees the emitted names.
    for filename in sorted(os.listdir("actors")):
        filepath = os.path.join("actors", filename)
        if os.path.isfile(filepath) and filename.endswith(".c"):
            scan_actor_source(filepath, pattern, display_lists,
                              display_list_declarations, {}, set(), verbose)

    # Public declarations determine constness even when a generated definition is
    # expressed through a macro that this lightweight parser cannot expand.
    for root, dirs, filenames in os.walk("actors"):
        dirs.sort()
        for filename in sorted(filenames):
            if not filename.endswith(".h"):
                continue
            filepath = os.path.join(root, filename)
            with open(filepath, "r", encoding="utf-8", errors="ignore") as f:
                record_lines(filepath, f.readlines(), pattern, display_lists,
                             display_list_declarations)

    for directory in ("bin", "levels"):
        for root, dirs, filenames in os.walk(directory):
            dirs.sort()
            for filename in sorted(filenames):
                if filename[filename.rfind("."):] not in FILE_EXTENSIONS:
                    continue
                filepath = os.path.join(root, filename)
                with open(filepath, "r", encoding="utf-8", errors="ignore") as f:
                    record_lines(filepath, f.readlines(), pattern, display_lists,
                                 display_list_declarations, verbose=verbose)

    # Add these manually because they are defined by a macro
    for name in CUSTOM_DEFINED:
        display_lists[name] = "DISPLAY_LIST_CONST"

    with open("include/display_lists.inl", "w", encoding="utf-8", newline="\n") as f:
        for name in sorted(display_lists):
            macro = display_lists[name]
            if name in display_list_declarations:
                macro = "DISPLAY_LIST_CONST" if display_list_declarations[name] else "DISPLAY_LIST_MUTABLE"
            f.write("%s(%s)\n" % (macro, name))

    print("Total display lists: %d" % (len(display_lists)))


if __name__ == "__main__":
    main()
