# Huffman tuần tự và OpenMP

Bộ nén đọc file nhị phân và tạo file `.huf` theo khối 64 KiB. Một cây Huffman dùng chung cho toàn file. Với cùng đầu vào, hai chế độ `seq` và `omp` tạo cùng chuỗi byte nén. File nén ở chế độ này có thể giải nén ở chế độ kia.

[Biên dịch và chạy test](#biên-dịch-và-chạy-test) · [Chạy thử](#chạy-thử) · [Dữ liệu](#sinh-dữ-liệu-và-so-hai-chế-độ) · [Đo thời gian](#đo-thời-gian) · [Kết quả](#số-đo-tích-hợp) · [Quy ước](RULES.md) · [Phân công](PHAN_CONG.md)

## Biên dịch và chạy test

Chạy các lệnh của trang này từ thư mục **`huffman/`**. Từ thư mục gốc, chạy `cd huffman`. Nếu đã biên dịch theo [README chính](../README.md#biên-dịch), có thể dùng `../build/huffman` và `../build/test_huffman_*` tương ứng thay cho các chương trình bên dưới.

### Linux với GCC

```bash
gcc -O3 -std=c11 -fopenmp -Wall -Wextra -Iinclude \
  src/main.c src/huffman_core.c src/huffman_io.c -o huffman
gcc -O3 -std=c11 -fopenmp -Wall -Wextra -Iinclude \
  test/test_huffman_core.c src/huffman_core.c -o test_huffman_core
gcc -O3 -std=c11 -fopenmp -Wall -Wextra -Iinclude \
  test/test_huffman_io.c src/huffman_core.c src/huffman_io.c -o test_huffman_io
```

### macOS với Apple Clang và libomp

```bash
omp_dir="$(brew --prefix libomp)"
clang -O3 -std=c11 -Wall -Wextra -Iinclude -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  src/main.c src/huffman_core.c src/huffman_io.c -L"$omp_dir/lib" -lomp -o huffman
clang -O3 -std=c11 -Wall -Wextra -Iinclude -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  test/test_huffman_core.c src/huffman_core.c -L"$omp_dir/lib" -lomp -o test_huffman_core
clang -O3 -std=c11 -Wall -Wextra -Iinclude -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  test/test_huffman_io.c src/huffman_core.c src/huffman_io.c \
  -L"$omp_dir/lib" -lomp -o test_huffman_io
```

Sau khi biên dịch với một trong hai cách trên, chạy cả hai bộ test.

```bash
./test_huffman_core
./test_huffman_io
./huffman --help
```

- [Test core](test/test_huffman_core.c) gồm 4 nhóm kiểm tra tần suất, trường hợp biên của cây, độ dài và tính tiền tố của mã, mã hóa rồi giải mã một chuỗi.
- [Test I/O](test/test_huffman_io.c) gồm 10 nhóm. Tám nhóm đầu nén 4 loại đầu vào bằng cả `seq` và `omp`. Nhóm đa khối dùng 200.000 byte và so kết quả ở 1, 3, 8 luồng. Nhóm cuối kiểm tra 5 trường hợp gồm sai bit đệm ở khối đơn hoặc khối đầu của file nhiều khối, dư byte, cắt cụt và sai độ dài bit.

## Chạy thử

| Tác vụ | Cú pháp |
| --- | --- |
| Nén tuần tự | `./huffman compress <nguồn> <đích.huf> seq` |
| Nén song song | `./huffman compress <nguồn> <đích.huf> omp [số_luồng]` |
| Giải nén tuần tự | `./huffman decompress <nguồn.huf> <đích> [seq]` |
| Giải nén song song | `./huffman decompress <nguồn.huf> <đích> omp [số_luồng]` |

Khi chọn `omp`, dùng số luồng nguyên dương hoặc bỏ qua để dùng cấu hình OpenMP mặc định. Khi giải nén, nếu bỏ chế độ, chương trình chọn `seq`. Dùng đường dẫn đích riêng vì chương trình ghi đè file đích.

```bash
demo_dir=$(mktemp -d)
printf 'AAAABBCD' > "$demo_dir/input.bin"
./huffman compress "$demo_dir/input.bin" "$demo_dir/demo.huf" seq
./huffman decompress "$demo_dir/demo.huf" "$demo_dir/restored.bin" omp 4
cmp "$demo_dir/input.bin" "$demo_dir/restored.bin"
wc -c < "$demo_dir/demo.huf"
od -An -tx1 -j2072 "$demo_dir/demo.huf"
```

Kết quả mong đợi là `cmp` trả mã 0, `wc` in `2074` và `od` in `0a dc`. Các ký hiệu A, B, C, D lần lượt nhận mã `0`, `10`, `110`, `111`. Chuỗi có 14 bit hữu ích. Hai bit 0 đệm cuối tạo thành hai byte `00001010 11011100`. Với mẫu nhỏ, phần đầu file chiếm phần lớn dung lượng.

## Mã hóa và giải mã song song theo khối

| Bước | Cách thực hiện trong chế độ OpenMP |
| --- | --- |
| Đọc và đếm tần suất | Đọc vào RAM. Mỗi luồng đếm vào bảng 256 phần tử riêng, sau đó cộng vào bảng chung trong vùng `critical` |
| Dựng cây và sinh mã | Tuần tự lấy hai nút có tần suất nhỏ nhất từ min-heap. Khi bằng nhau, ưu tiên nút tạo trước. Nhánh trái là 0, nhánh phải là 1 |
| Xác định vị trí ghi | Đếm số bit từng khối song song. Làm tròn lên số byte của từng khối rồi cộng dồn tuần tự để tính vị trí bắt đầu |
| Mã hóa | Mỗi luồng ghi vào vùng byte riêng trong RAM. Sau khi các luồng hoàn tất, ghi phần đầu và dữ liệu nén ra file theo thứ tự |
| Giải mã | Đọc độ dài từng khối, tính lại vị trí bắt đầu, giải mã từng khối vào đúng vùng đầu ra rồi gộp và kiểm tra bảng tần suất |

Với ba khối minh họa dài 9, 16, 3 bit, mỗi khối chiếm lần lượt 2, 2, 1 byte. Vị trí bắt đầu trong vùng dữ liệu nén là 0, 2, 4. Vì mỗi khối bắt đầu ở biên byte, các luồng có thể ghi đồng thời mà vẫn giữ đúng thứ tự.

Số luồng mã hóa và giải mã được giới hạn bởi số khối. Với một khối hoặc một luồng, chương trình dùng vòng lặp tuần tự cho bước xử lý khối. Chương trình giữ cả dữ liệu gốc và vùng dữ liệu nén trong RAM khi xử lý. [Đếm và dựng cây](src/huffman_core.c) · [Xử lý khối và ghi file](src/huffman_io.c)

## Định dạng file nén

Phần đầu cố định chiếm 2.064 byte. Các trường số nguyên được ghi theo thứ tự little-endian.

| Phần | Kích thước | Nội dung |
| --- | ---: | --- |
| Kích thước gốc | 8 byte | Số byte cần khôi phục |
| Bảng tần suất | 2.048 byte | 256 giá trị `uint64_t` theo thứ tự byte 0–255 |
| Cỡ khối gốc | 4 byte | Tối đa 65.536 byte mỗi khối, bằng 0 khi file rỗng |
| Số khối | 4 byte | `block_count`, bằng 0 khi file rỗng |
| Bảng độ dài bit | `8 × block_count` byte | Số bit hữu ích trong từng khối |
| Dữ liệu nén | Thay đổi | Các khối ghi từ bit cao xuống thấp trong mỗi byte, đệm 0 ở cuối từng khối |

File rỗng chỉ chứa phần đầu cố định. Với 16 MiB đầu vào, 256 khối cần 2.048 byte cho bảng độ dài bit. Cộng thêm cỡ khối và số khối, phần mở rộng so với định dạng cũ là 2.056 byte. Bản đọc hiện tại yêu cầu thông tin khối. Với file tạo trước khi chuyển sang định dạng phân khối, hãy giải nén bằng phiên bản đã tạo file rồi nén lại bằng phiên bản này. [Quy ước chi tiết](RULES.md)

## Sinh dữ liệu và so hai chế độ

[Script sinh dữ liệu](scripts/generate_data.py) dùng thư viện chuẩn Python 3.9 trở lên. Mỗi cỡ tạo một file văn bản lặp (`text`) và một file byte giả ngẫu nhiên (`uniform`). Bộ đầy đủ gồm 6 file, tổng 162 MiB. Script dừng khi gặp tên file đã có, vì vậy nên dùng thư mục mới cho mỗi lần sinh.

```bash
data_dir=$(mktemp -d)
python3 scripts/generate_data.py --output-dir "$data_dir" --sizes-mib 1 16 64 --seed 4364
input="$data_dir/text_1mib.bin"

./huffman compress "$input" "$data_dir/seq.huf" seq
./huffman compress "$input" "$data_dir/omp.huf" omp 4
cmp "$data_dir/seq.huf" "$data_dir/omp.huf"
./huffman decompress "$data_dir/seq.huf" "$data_dir/seq.bin" seq
./huffman decompress "$data_dir/seq.huf" "$data_dir/omp.bin" omp 4
cmp "$input" "$data_dir/seq.bin"
cmp "$input" "$data_dir/omp.bin"
```

Cả ba lệnh `cmp` trả mã 0 khi hai file tương ứng khớp từng byte. Giữ cùng cửa sổ Terminal để dùng lại `data_dir` ở bước đo.

### Bộ dữ liệu bàn giao cho TV1

Dùng `shasum -a 256 "$data_dir"/text_*.bin "$data_dir"/uniform_*.bin` trên macOS hoặc `sha256sum "$data_dir"/text_*.bin "$data_dir"/uniform_*.bin` trên Linux để đối chiếu dữ liệu gốc.

| Tệp | SHA-256 |
| --- | --- |
| `text_1mib.bin` | `b7eb0982af6cf4a180d9bf4c74df4f07074349db176d2881df39ba95222fbd84` |
| `text_16mib.bin` | `d95ba338fc86a9e4db30cbcff21797147390a9da26b02167a8121f384c5d395e` |
| `text_64mib.bin` | `5791bd88cd9d12fc58a4592f83c683d2afa5e5b67cf14de5ad8207811f590f8b` |
| `uniform_1mib.bin` | `ffc4540d6012b62a4732d9a9db06d5b8aa30bd4a8b014a5f70ceae536110da8c` |
| `uniform_16mib.bin` | `ac36efd7cfbeb72a0023b3346a423e0e10a05cc0f75e4950a3a0384d0431afb3` |
| `uniform_64mib.bin` | `14227ee208ae47e3fd18ff119f0f5747a043cb7a674b0b9797b4ed8f01ee0883` |

### Dung lượng và độ chính xác

Với sáu file trên, nhóm chạy bản tuần tự và OpenMP ở 1, 2, 4, 8 luồng trên [mã nguồn 7f273e5](https://github.com/tung-duong1005/mi4364-ttss/tree/7f273e5). Các file nén từ cùng đầu vào khớp từng byte ở cả năm cấu hình. Cả 30 lượt giải nén đều khôi phục chính xác dữ liệu gốc.

| Cỡ đầu vào | Văn bản lặp sau nén (byte) | Dung lượng giảm | Byte giả ngẫu nhiên sau nén (byte) | Dung lượng tăng |
| ---: | ---: | ---: | ---: | ---: |
| 1 MiB | 583.622 | 44,34% | 1.050.768 | 2.192 byte |
| 16 MiB | 9.306.992 | 44,53% | 16.781.328 | 4.112 byte |
| 64 MiB | 37.221.776 | 44,54% | 67.119.120 | 10.256 byte |

Tỷ lệ tiết kiệm được tính bằng `(1 − kích thước file nén / kích thước file gốc) × 100%`. Với ba mẫu giả ngẫu nhiên này, phần dữ liệu mã hóa có kích thước bằng đầu vào. Phần tăng thêm đúng bằng `2.064 + 8 × số khối` byte. Chỉ số này phản ánh dung lượng lưu trữ, còn hệ số tăng tốc bên dưới so sánh thời gian chạy.

## Đo thời gian

Bản `7f273e5` gặp lỗi liên kết khi biên dịch [chương trình đo từng giai đoạn](benchmark/huffman_bench.c). Hai hàm `compress_file_timed` và `decompress_file_timed` mới có khai báo trong [huffman_timing.h](include/huffman_timing.h), còn thiếu phần định nghĩa.

Có thể đo **toàn bộ lệnh nén và giải nén** bằng đoạn Python dưới đây sau khi sinh dữ liệu. Đoạn lệnh dùng cùng đầu vào cho mọi cấu hình, làm nóng một lượt, xoay thứ tự chạy qua 5 lượt đo và so byte sau khi dừng đồng hồ. Đổi `text_1mib.bin` thành một trong sáu tên file ở bảng trên để thử dữ liệu khác.

```bash
python3 - "$data_dir" text_1mib.bin <<'PY'
import statistics
import subprocess
import sys
import time
from pathlib import Path
from tempfile import TemporaryDirectory

source = Path(sys.argv[1]) / sys.argv[2]
modes = [["seq"], ["omp", "1"], ["omp", "2"], ["omp", "4"], ["omp", "8"]]

with TemporaryDirectory() as work:
    archive = Path(work) / "reference.huf"
    output = Path(work) / "result"
    subprocess.run(["./huffman", "compress", source, archive, "seq"], check=True)

    for op, src, ref in [("compress", source, archive), ("decompress", archive, source)]:
        samples = {" ".join(mode): [] for mode in modes}
        for turn in range(6):
            shift = max(0, turn - 1)
            for mode in modes[shift:] + modes[:shift]:
                command = ["./huffman", op, src, output, *mode]
                start = time.perf_counter()
                subprocess.run(command, check=True)
                elapsed_ms = (time.perf_counter() - start) * 1000
                subprocess.run(["cmp", ref, output], check=True)
                if turn > 0:
                    samples[" ".join(mode)].append(elapsed_ms)
        baseline = statistics.median(samples["seq"])
        for mode, times in samples.items():
            median = statistics.median(times)
            print(op, mode, f"{median:.2f} ms", f"{baseline / median:.2f}x")
PY
```

Mỗi dòng in tác vụ, chế độ, trung vị thời gian và hệ số tăng tốc so với bản tuần tự. Phép đo bao gồm khởi chạy tiến trình, đọc, xử lý và ghi file. Muốn đánh giá riêng khâu đếm tần suất cần đo quanh lời gọi `count_freq_seq` hoặc `count_freq_omp` sau khi dữ liệu đã nằm trong RAM.

## Số đo tích hợp

Bảng dưới đây ghi lại phép đo của nhóm với [phiên bản phân khối ban đầu](https://github.com/tung-duong1005/mi4364-ttss/tree/e768082). Máy đo dùng Apple M2 có 8 lõi CPU (4P + 4E), RAM 16 GB, macOS 26.0.1, Apple Clang 17.0.0, Homebrew libomp 23.1.6 và cờ `-O3`. Mỗi ô thời gian là trung vị 5 lượt tính bằng mili giây, gồm khởi chạy tiến trình và đọc ghi file. Nhóm chạy làm nóng trước khi đo, xoay thứ tự các cấu hình và dùng `cmp` ngoài khoảng bấm giờ.

### Giải nén (1 lượt trên RAM)

Mỗi hàng dùng chung một file `.huf` cho cả năm cấu hình.

| Dữ liệu | Kích thước | Tuần tự | OpenMP 1 | OpenMP 2 | OpenMP 4 | OpenMP 8 | Tăng tốc (T_seq / T_8) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Văn bản lặp | 1 MiB | 8.66 | 8.83 | 6.33 | 5.16 | 4.99 | 1.74× |
| Byte giả ngẫu nhiên | 1 MiB | 10.93 | 10.99 | 7.27 | 6.14 | 5.22 | 2.09× |
| Văn bản lặp | 16 MiB | 91.03 | 91.10 | 53.10 | 31.76 | 27.01 | 3.37× |
| Byte giả ngẫu nhiên | 16 MiB | 131.01 | 131.38 | 72.69 | 42.94 | 32.67 | 4.01× |
| Văn bản lặp | 64 MiB | 381.59 | 354.86 | 205.66 | 119.93 | 97.48 | 3.91× |
| Byte giả ngẫu nhiên | 64 MiB | 515.95 | 526.29 | 286.05 | 169.64 | 121.01 | 4.26× |

Ở cấu hình `omp 1`, hàm giải mã dùng cùng vòng lặp xử lý khối với `seq`. Với văn bản 16 MiB và cùng 4 luồng, thời gian giải nén giảm từ 101,41 ms ở bản cũ xuống 31,76 ms ở bản phân khối, tương ứng **3,19×**. [Bảng đo phiên bản cũ](https://github.com/tung-duong1005/mi4364-ttss/blob/aa18062/huffman/README.md#giải-nén)

### Nén (đếm tần suất + mã hóa Prefix-Sum)

Cả năm cấu hình dùng cùng một file đầu vào cho mỗi hàng. Kết quả nén khớp từng byte giữa các cấu hình.

| Dữ liệu | Kích thước | Tuần tự | OpenMP 1 | OpenMP 2 | OpenMP 4 | OpenMP 8 | Tăng tốc (T_seq / T_8) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Văn bản lặp | 1 MiB | 7.04 | 7.35 | 6.83 | 5.11 | 4.77 | 1.48× |
| Byte giả ngẫu nhiên | 1 MiB | 8.94 | 8.57 | 8.22 | 6.13 | 5.30 | 1.69× |
| Văn bản lặp | 16 MiB | 73.47 | 73.65 | 64.45 | 37.60 | 28.01 | 2.62× |
| Byte giả ngẫu nhiên | 16 MiB | 101.97 | 101.20 | 90.05 | 55.05 | 40.92 | 2.49× |
| Văn bản lặp | 64 MiB | 283.04 | 283.55 | 240.49 | 137.19 | 110.04 | 2.57× |
| Byte giả ngẫu nhiên | 64 MiB | 385.59 | 383.18 | 333.35 | 189.38 | 129.44 | 2.98× |

Với các file 16 và 64 MiB, hệ số tăng tốc ở 8 luồng đạt **2,49× đến 2,98×** khi nén và **3,37× đến 4,26×** khi giải nén. Với file 1 MiB, thời gian nén tuần tự chỉ khoảng 7–9 ms nên số mili giây tiết kiệm được nhỏ hơn.
