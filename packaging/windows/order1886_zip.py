# SPDX-License-Identifier: GPL-2.0-or-later
"""Write the Windows package ZIP with POSIX member names.

Windows PowerShell 5.1's Compress-Archive (.NET Framework) stores "The Order 1886\\bin\\x.dll",
while PowerShell 7 and the updater (updates.StageArchive) expect "The Order 1886/bin/x.dll".
Writing the archive here makes the package independent of the host PowerShell version.

    python order1886_zip.py <package folder> <output.zip>
"""
import sys
import zipfile
from pathlib import Path


def write_zip(folder, output):
    folder = Path(folder)
    root = folder.name
    files = sorted(p for p in folder.rglob("*") if p.is_file())
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in files:
            archive.write(path, f"{root}/{path.relative_to(folder).as_posix()}")
    return len(files)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    print(f"zipped {write_zip(sys.argv[1], sys.argv[2])} files")
