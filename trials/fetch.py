import sys
import tarfile
import urllib.request
from pathlib import Path

ARCHIVE_URL = "https://storage.googleapis.com/mathematics-dataset/mathematics_dataset-v1.0.tar.gz"
MODULES = ["polynomials__expand", "polynomials__collect", "polynomials__simplify_power", "arithmetic__simplify_surd"]
SPLITS = ["train-easy", "interpolate", "train-hard", "train-medium"]
CACHE = Path(__file__).resolve().parent / "cache"


def wanted(member_name):
    parts = member_name.split("/")
    return len(parts) == 3 and parts[1] in SPLITS and parts[2].removesuffix(".txt") in MODULES


def main():
    CACHE.mkdir(exist_ok=True)
    needed = len(MODULES) * len(SPLITS)
    if all((CACHE / f"{split}__{module}.txt").exists() for split in SPLITS for module in MODULES):
        print(f"{needed}/{needed} files already here")
        return
    found = 0
    with urllib.request.urlopen(ARCHIVE_URL) as response:
        with tarfile.open(fileobj=response, mode="r|gz") as archive:
            for member in archive:
                if not member.isfile() or not wanted(member.name):
                    continue
                split, module = member.name.split("/")[1:]
                target = CACHE / f"{split}__{module}"
                target.write_bytes(archive.extractfile(member).read())
                found += 1
                print(f"{target.name:<50} {member.size:>10} bytes", flush=True)
                if found == needed:
                    break
    print(f"{found}/{needed} files")
    sys.exit(0 if found == needed else 1)


if __name__ == "__main__":
    main()