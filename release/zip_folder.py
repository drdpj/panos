"""Make FOLDER.zip.   usage: zip_folder.py FOLDER"""

import pathlib
import sys
import zipfile

folder = pathlib.Path(sys.argv[1])
with zipfile.ZipFile(f'{folder}.zip', 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for path in sorted(folder.rglob('*')):
        if path.is_file():
            z.write(path)
