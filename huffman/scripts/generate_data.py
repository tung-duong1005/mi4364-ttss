"""Sinh file nhị phân có thể tái tạo để đo chương trình Huffman."""

import argparse
from pathlib import Path
from random import Random


MIB = 1024 * 1024
TEXT_PATTERN = b"Huffman compression with C and OpenMP.\n"


def positive_int(text: str) -> int:
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError("kich thuoc phai la so nguyen duong")
    return value


def generate_file(path: Path, size: int, profile: str, seed: int) -> None:
    rng = Random(seed)
    pattern = (TEXT_PATTERN * (MIB // len(TEXT_PATTERN) + 1))[:MIB]

    with path.open("xb") as output:
        remaining = size
        while remaining > 0:
            count = min(remaining, MIB)
            block = rng.randbytes(count) if profile == "uniform" else pattern[:count]
            output.write(block)
            remaining -= count


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=Path("data"))
    parser.add_argument("--sizes-mib", type=positive_int, nargs="+", default=[1, 16, 64])
    parser.add_argument("--seed", type=int, default=4364)
    args = parser.parse_args()

    try:
        args.output_dir.mkdir(parents=True, exist_ok=True)
        for size in dict.fromkeys(args.sizes_mib):
            for profile in ("text", "uniform"):
                path = args.output_dir / f"{profile}_{size}mib.bin"
                generate_file(path, size * MIB, profile, args.seed)
                print(f"{path} ({size} MiB)")
    except OSError as error:
        parser.exit(1, f"Khong sinh duoc du lieu {error}\n")


if __name__ == "__main__":
    main()
