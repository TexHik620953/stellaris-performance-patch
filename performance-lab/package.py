"""Package only the two independent test mods and the local diagnostic tools."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent


def package():
    files = {name:root/name for name in ("README.md","measure.py","reuse.py","launch-jemalloc.sh","merge_lab.cpp","search_lab.cpp")}
    for name in ("blp_delay","blp_design"):
        descriptor = (root/name/"descriptor.mod").read_text(encoding="utf-8").strip()
        external = (root/(name+".mod")).read_text(encoding="utf-8").strip()
        if external != descriptor + f'\npath="mod/{name}"':
            raise ValueError(name)
        for path in (name+".mod", name+"/descriptor.mod", name+"/common/defines/zz_"+name+".txt"):
            files["mod/"+path] = root/path
    for path in ("descriptor.mod","common/on_actions/bl_debug.txt","events/bl_debug.txt"):
        files["optional/mod/bl_debug/"+path] = root.parent/"monitor"/path
    target = root.parent/"Stellaris-Performance-Lab.zip"
    with ZipFile(target, "w", ZIP_DEFLATED) as z:
        for path,src in files.items():
            data=src.read_bytes()
            if path=="optional/mod/bl_debug/descriptor.mod":
                data=b"\n".join(line for line in data.splitlines()
                               if not line.startswith((b"remote_file_id",b"picture=")))+b"\n"
                z.writestr("optional/mod/bl_debug.mod",data+b'path="mod/bl_debug"\n')
            z.writestr(path,data)
    with ZipFile(target) as z:
        if z.testzip() is not None:
            raise ValueError("Corrupt archive")
    return target


if __name__=="__main__":
    print(package())
