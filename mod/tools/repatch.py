#!/usr/bin/env python3
"""repatch.py - carry an edit of the runtime through every patch of the mod (29.11.2026).

What setup builds the runtime of the game from (dcme_install.py, step_apply_mod):
  1. psxrecomp at the pinned commit + mod/patches/psxrecomp-dcme.dcpatch    the framework files the mod edits
  2. mod/src/runtime and mod/src/include copied over it                     -> the tree of USA v1.1
  3. for another disc, mod/versions/<id>/runtime.dcpatch over that          -> the tree of that version
Each patch checks the sha256 of every file it edits, and the 19 version patches are made against the USA tree. So an
edit of a file of layer 1, or of a mod file a version patch edits, makes the patches above it refuse. This tool lays
the trees out and makes the patches anew.

    python repatch.py tree <psxrecomp.zip or folder> <work>
        <work>/base      psxrecomp as it is
        <work>/usa       layers 1 + 2: edit the FRAMEWORK files here (runtime/src/main.cpp, memory.c ...)
        <work>/old       the trees as they were, for the three-way merge
        The mod's own files stay in mod/src and are edited there.
    python repatch.py make <work>
        copies mod/src into <work>/usa, writes psxrecomp-dcme.dcpatch from base to usa, carries the change of every
        file a version patch edits into that version (git merge-file: the version's lines and the new USA lines, both
        against the old USA tree), writes its runtime.dcpatch, then verifies all of it from scratch
    python repatch.py verify <psxrecomp.zip or folder>
        from scratch, as setup does: the framework patch, the mod files and each version patch apply; the framework
        patch holds no text of psxrecomp (posdiff audit)

The generated code of the game (mod/generated, versions/*/hooks.dcpatch) is not touched: it comes from the disc.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

TOOLS = os.path.dirname(os.path.abspath(__file__))
MOD = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import posdiff  # noqa: E402

FW_PATCH = os.path.join(MOD, 'patches', 'psxrecomp-dcme.dcpatch')
MOD_SRC = [(os.path.join(MOD, 'src', 'runtime'), 'runtime/src'), (os.path.join(MOD, 'src', 'include'), 'runtime/include')]


def p(root, rel):
    return os.path.join(root, rel.replace('/', os.sep))


def read(path):
    with open(path, 'rb') as f:
        return f.read()


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)


def rels_of(patch):
    return [f['rel'] for f in posdiff.parse(patch)]


def versions():
    """(id, path of its runtime.dcpatch) of every version that has one, in folder order."""
    out = []
    vdir = os.path.join(MOD, 'versions')
    for vid in sorted(os.listdir(vdir)):
        info = os.path.join(vdir, vid, 'version.txt')
        if not os.path.isfile(info):
            continue
        keys = {}
        for line in read(info).decode('utf-8-sig').splitlines():
            if '=' in line and not line.lstrip().startswith('#'):
                k, v = line.split('=', 1)
                keys[k.strip()] = v.strip()
        if keys.get('runtime_patch'):
            out.append((vid, os.path.join(vdir, vid, keys['runtime_patch'])))
    return out


def mod_files():
    """{rel in the tree: file in mod/src} - what step_apply_mod copies (the files of each folder, no subfolders)."""
    out = {}
    for src, dst in MOD_SRC:
        for name in sorted(os.listdir(src)):
            if os.path.isfile(os.path.join(src, name)):
                out[dst + '/' + name] = os.path.join(src, name)
    return out


def unpack(src, dest):
    """psxrecomp from its GitHub archive (one folder inside) or from a folder, into dest."""
    if os.path.isdir(src):
        shutil.copytree(src, dest)
        return
    tmp = tempfile.mkdtemp(prefix='repatch_')
    try:
        with zipfile.ZipFile(src) as z:
            z.extractall(tmp)
        inner = [n for n in os.listdir(tmp) if os.path.isdir(os.path.join(tmp, n))]
        if len(inner) != 1:
            sys.exit('repatch: %s should hold one folder, it holds %s' % (src, inner))
        shutil.move(os.path.join(tmp, inner[0]), dest)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def lay_usa(base, dest):
    """Layers 1 + 2: psxrecomp, the framework patch, the mod files."""
    shutil.copytree(base, dest)
    posdiff.apply(FW_PATCH, dest)
    for rel, src in mod_files().items():
        write(p(dest, rel), read(src))


def lay_version(usa, patch, dest):
    """The files a version patch edits, taken from the USA tree and patched."""
    for rel in rels_of(patch):
        write(p(dest, rel), read(p(usa, rel)))
    posdiff.apply(patch, dest)


def cmd_tree(src, work):
    if os.path.exists(work):
        sys.exit('repatch: %s exists - give a new folder' % work)
    unpack(src, os.path.join(work, 'base'))
    lay_usa(os.path.join(work, 'base'), os.path.join(work, 'usa'))
    shutil.copytree(os.path.join(work, 'usa'), os.path.join(work, 'old', 'usa'))
    for vid, patch in versions():
        lay_version(os.path.join(work, 'usa'), patch, os.path.join(work, 'old', 'versions', vid))
    print('repatch: %s is ready - edit framework files in %s, the mod files in %s'
          % (work, os.path.join(work, 'usa'), os.path.join(MOD, 'src')))


def merge3(ours, base, theirs):
    """git merge-file: the lines of the version (ours) and of the new USA tree (theirs) against the old USA tree."""
    with tempfile.TemporaryDirectory(prefix='repatch_') as t:
        names = []
        for name, data in (('ours', ours), ('base', base), ('theirs', theirs)):
            names.append(os.path.join(t, name))
            write(names[-1], data)
        r = subprocess.run(['git', 'merge-file', '-p', '--quiet'] + names, stdout=subprocess.PIPE)
        return r.stdout, r.returncode


def cmd_make(work):
    base, usa, old = (os.path.join(work, n) for n in ('base', 'usa', os.path.join('old', 'usa')))
    mods = mod_files()
    # a mod file is edited in mod/src: a change made to its copy in the work tree would be lost
    for rel in mods:
        if read(p(usa, rel)) != read(p(old, rel)) and read(p(usa, rel)) != read(mods[rel]):
            sys.exit('repatch: %s was edited in the work tree - edit %s instead' % (rel, mods[rel]))
    for rel, src in mods.items():
        write(p(usa, rel), read(src))

    # the framework patch: the files it edited before, then any other framework file that differs from psxrecomp
    rels = rels_of(FW_PATCH)
    for root, _, files in os.walk(usa):
        for name in files:
            rel = os.path.relpath(os.path.join(root, name), usa).replace(os.sep, '/')
            if rel in mods or rel in rels:
                continue
            if not os.path.isfile(p(base, rel)):
                sys.exit('repatch: %s is new - a patch cannot create files, put it into mod/src' % rel)
            if read(p(base, rel)) != read(p(usa, rel)):
                rels.append(rel)
    posdiff.make(FW_PATCH, base, usa, rels)

    conflicts = []
    for vid, patch in versions():
        vold = os.path.join(work, 'old', 'versions', vid)
        vnew = os.path.join(work, 'new', 'versions', vid)
        vrels = rels_of(patch)
        for rel in vrels:
            ou, nu, ov = read(p(old, rel)), read(p(usa, rel)), read(p(vold, rel))
            if nu == ou:
                nv = ov
            else:
                nv, bad = merge3(ov, ou, nu)
                if bad:
                    conflicts.append('%s: %s' % (vid, rel))
            write(p(vnew, rel), nv)
        if not conflicts:
            posdiff.make(patch, usa, vnew, vrels)
    if conflicts:
        sys.exit('repatch: the edit does not merge into these version files - nothing of the versions is written:\n  '
                 + '\n  '.join(conflicts))

    # the new state is the old one of the next edit
    shutil.rmtree(os.path.join(work, 'old'))
    shutil.copytree(usa, old)
    shutil.move(os.path.join(work, 'new', 'versions'), os.path.join(work, 'old', 'versions'))
    shutil.rmtree(os.path.join(work, 'new'), ignore_errors=True)
    return cmd_verify(base)


def cmd_verify(src):
    failed = []
    with tempfile.TemporaryDirectory(prefix='repatch_verify_') as t:
        base = os.path.join(t, 'base')
        unpack(src, base)
        if posdiff.audit(FW_PATCH, base):
            failed.append('psxrecomp-dcme.dcpatch holds text of psxrecomp (posdiff audit)')
        usa = os.path.join(t, 'usa')
        try:
            lay_usa(base, usa)
        except SystemExit as e:
            sys.exit('repatch: the framework patch does not apply: %s' % e)
        for vid, patch in versions():
            try:
                lay_version(usa, patch, os.path.join(t, 'versions', vid))
            except SystemExit as e:
                failed.append('%s: %s' % (vid, e))
    if failed:
        print('repatch: FAILED\n  ' + '\n  '.join(str(f) for f in failed))
        return 1
    print('repatch: the framework patch and %d version patches apply' % len(versions()))
    return 0


def main(argv):
    if len(argv) == 3 and argv[0] == 'tree':
        cmd_tree(argv[1], argv[2])
        return 0
    if len(argv) == 2 and argv[0] == 'make':
        return cmd_make(argv[1])
    if len(argv) == 2 and argv[0] == 'verify':
        return cmd_verify(argv[1])
    sys.exit(__doc__.split('\n\n')[2])


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
