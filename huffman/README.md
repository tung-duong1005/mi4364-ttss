# Huffman tuần tự và OpenMP

Chạy các lệnh dưới đây từ thư mục `huffman/`. Chương trình dùng C11. Hai chế độ nén dùng chung cây Huffman, bảng mã và định dạng file phân khối cố định (`64 KiB`/khối), nên file nén `seq` và `omp` luôn giống nhau từng byte với mọi số luồng. Khi nén, chế độ `omp` dùng OpenMP cho cả **đếm tần suất** lẫn **mã hóa luồng bit theo Prefix-Sum**. Khi giải nén, cả `seq` và `omp` đều nạp payload vào RAM và giải mã **1 lượt duy nhất** nhờ bảng độ dài bit lưu trong Header.

[Phần báo cáo TV2 về định dạng file, kiểm thử và kiểm chứng](BAO_CAO_TV2.md)

## Biên dịch và chạy test

Với GCC hỗ trợ OpenMP:

```bash
gcc -O3 -std=c11 -fopenmp -Wall -Wextra -Iinclude \
  src/main.c src/huffman_core.c src/huffman_io.c -o huffman

gcc -O3 -std=c11 -fopenmp -Wall -Wextra -Iinclude \
  test/test_huffman_io.c src/huffman_core.c src/huffman_io.c -o test_huffman_io
./test_huffman_io
```

Với Apple Clang và `libomp` đã cài bằng Homebrew:

```bash
omp_dir="$(brew --prefix libomp)"
clang -O3 -std=c11 -Wall -Wextra -Iinclude \
  -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  src/main.c src/huffman_core.c src/huffman_io.c -L"$omp_dir/lib" -lomp -o huffman

clang -O3 -std=c11 -Wall -Wextra -Iinclude \
  -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  test/test_huffman_io.c src/huffman_core.c src/huffman_io.c \
  -L"$omp_dir/lib" -lomp -o test_huffman_io
./test_huffman_io
```

## Sinh dữ liệu và so hai chế độ

Script dùng Python 3.9 trở lên. Cùng kích thước và cùng `seed` cho phép tạo lại dữ liệu đầu vào. Script tạo một file có mẫu văn bản lặp và một file chứa các byte giả ngẫu nhiên cho mỗi kích thước.

```bash
python3 scripts/generate_data.py --output-dir data --sizes-mib 1 16 64 --seed 4364

./huffman compress data/text_1mib.bin data/text-seq.huf seq
./huffman compress data/text_1mib.bin data/text-omp.huf omp 4
cmp data/text-seq.huf data/text-omp.huf
./huffman decompress data/text-seq.huf data/text-seq-restored.bin seq
./huffman decompress data/text-seq.huf data/text-omp-restored.bin omp 4
cmp data/text_1mib.bin data/text-seq-restored.bin
cmp data/text_1mib.bin data/text-omp-restored.bin
```

`cmp` trả mã `0` khi hai file giống nhau từng byte. Với chế độ `omp`, có thể truyền số luồng dương hoặc dùng số luồng mặc định của OpenMP. Lệnh `decompress` mặc định dùng `seq` khi bỏ qua chế độ.

### Bộ dữ liệu bàn giao cho TV1

Bộ thí nghiệm gồm hai loại dữ liệu `text` và `uniform`, mỗi loại có ba kích thước 1, 16 và 64 MiB. Dùng seed `4364` ở mọi lần sinh. Lệnh dưới đây tạo thư mục mới để tránh ghi đè dữ liệu đã có.

```bash
data_dir=$(mktemp -d)
python3 scripts/generate_data.py --output-dir "$data_dir" --sizes-mib 1 16 64 --seed 4364
shasum -a 256 "$data_dir"/*.bin
```

| Tệp | SHA-256 |
| --- | --- |
| `text_1mib.bin` | `b7eb0982af6cf4a180d9bf4c74df4f07074349db176d2881df39ba95222fbd84` |
| `text_16mib.bin` | `d95ba338fc86a9e4db30cbcff21797147390a9da26b02167a8121f384c5d395e` |
| `text_64mib.bin` | `5791bd88cd9d12fc58a4592f83c683d2afa5e5b67cf14de5ad8207811f590f8b` |
| `uniform_1mib.bin` | `ffc4540d6012b62a4732d9a9db06d5b8aa30bd4a8b014a5f70ceae536110da8c` |
| `uniform_16mib.bin` | `ac36efd7cfbeb72a0023b3346a423e0e10a05cc0f75e4950a3a0384d0431afb3` |
| `uniform_64mib.bin` | `14227ee208ae47e3fd18ff119f0f5747a043cb7a674b0b9797b4ed8f01ee0883` |

Đo bản tuần tự và OpenMP 1, 2, 4, 8 luồng trên cùng đầu vào. Với phép đo giải nén, dùng cùng một file `.huf` cho mọi cấu hình và so kết quả với file gốc sau khi bấm giờ. Các bảng số đo ban đầu bên dưới dùng hai kích thước 1 và 16 MiB. Cỡ 64 MiB đã được kiểm chứng từng byte và có thể dùng trong lượt đo của TV1.

## Định dạng file nén

| Phần | Kích thước | Nội dung |
| --- | ---: | --- |
| Kích thước gốc | 8 byte | Số byte cần khôi phục (`uint64_t`, little-endian) |
| Bảng tần suất | 2.048 byte | 256 số nguyên 64 bit (`uint64_t`, little-endian), theo thứ tự byte 0–255 |
| Cỡ khối gốc | 4 byte | Số byte gốc tối đa mỗi khối (`uint32_t`, mặc định `65.536` = 64 KiB; `0` nếu file rỗng) |
| Số khối | 4 byte | `block_count` (`uint32_t`, `0` nếu file rỗng) |
| Bảng độ dài bit | `8 × block_count` byte | Số bit hợp lệ `block_bit_lengths[i]` (`uint64_t`) của từng khối |
| Dữ liệu nén | Thay đổi | `block_count` khối mã Huffman căn biên byte (MSB trước), các bit thấp dư của mỗi khối đệm `0` |

Chi phí phần tiêu đề mở rộng rất nhỏ: với tệp `16 MiB` (`256` khối), bảng độ dài bit chỉ tốn `2.056` byte (~`0,012%`). [Quy ước kỹ thuật](RULES.md)

## Mã hóa và giải mã song song theo khối

- **Mã hóa song song (Prefix-Sum):** Dữ liệu gốc được chia thành các khối `64 KiB` độc lập. Chế độ `omp` (1) đếm số bit `block_bit_lengths[i]` của từng khối song song, (2) cộng dồn Prefix-Sum ra vị trí byte bắt đầu `byte_offset[i]` (căn biên byte để không xung đột ghi), và (3) mã hóa song song từng khối vào vùng nhớ tách biệt rồi ghi một lần ra đĩa bằng `fwrite`.
- **Giải mã song song 1 lượt:** Đọc bảng `block_bit_lengths` từ Header, tính `byte_offset[i]` bằng Prefix-Sum, nạp toàn bộ payload vào RAM rồi dùng `#pragma omp parallel` (`schedule(guided) nowait`) để mỗi luồng nhảy thẳng tới đầu khối và giải mã **1 lượt duy nhất** (bỏ hoàn toàn bước quét tuần tự `index_payload` trước đây). Mỗi luồng tự đếm `local_freq[256]` để đối chiếu toàn vẹn với bảng tần suất trong Header sau khi gộp. Bản `seq` dùng chung cơ chế đọc RAM 1 lượt để đảm bảo so sánh công bằng về I/O.

## Kiểm thử và kiểm chứng

Bộ test gồm **10 nhóm kiểm thử**: nén với `seq` và `omp` trên file rỗng, file 9 byte `A`, dữ liệu đồng tần suất (`ABABABAB`), dữ liệu nhị phân, **dữ liệu đa khối 200 KB (4 khối, kiểm tra `seq == omp` ở 1, 3, 8 luồng)**, cùng **5 ca lỗi file hỏng** (bit đệm khác `0` ở khối đơn, bit đệm khác `0` ở khối giữa, dư byte rác cuối file, cắt cụt payload, sai `block_bit_length`). Với mỗi ca lỗi, cả `seq` và `omp` đều trả `false` và giữ nguyên nội dung file đích đang có.

Ca 9 byte `A` tạo file nén dài **2.074 byte** (2.064 byte header cố định + 8 byte `bit_length = 9` + 2 byte payload `00 00`).

Để đo thời gian, dùng cùng file đầu vào và cùng bản biên dịch. Ghi riêng thời gian đếm tần suất và tổng thời gian nén. Khi đo giải nén, chạy các chế độ trên cùng file `.huf`.

## Số đo tích hợp

Chạy trên Apple M2 có 8 lõi CPU (4P + 4E) và 16 GB RAM, macOS 26.0.1, Apple Clang 17.0.0 và Homebrew `libomp 23.1.6`, với cờ `-O3`. Phép đo dùng core TV1 tại commit `ab72ce3` (đã sửa `count_freq_seq` về duyệt 1 lượt `1×n`). Chạy làm nóng mỗi cấu hình trước khi đo, xoay vòng thứ tự giữa các lượt và kiểm chứng bằng `cmp` ngoài khoảng bấm giờ.

### Giải nén (1 lượt trên RAM)

Trung vị của 5 lượt, đơn vị ms (bao gồm khởi chạy tiến trình, đọc và ghi file). Mỗi hàng dùng chung một file `.huf` cho cả năm cấu hình.

| Dữ liệu | Kích thước | Tuần tự | OpenMP 1 | OpenMP 2 | OpenMP 4 | OpenMP 8 | Tăng tốc (p=8 / seq) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Văn bản lặp | 1 MiB | 8.66 | 8.83 | 6.33 | 5.16 | 4.99 | 1.74× |
| Byte giả ngẫu nhiên | 1 MiB | 10.93 | 10.99 | 7.27 | 6.14 | 5.22 | 2.09× |
| Văn bản lặp | 16 MiB | 91.03 | 91.10 | 53.10 | 31.76 | 27.01 | 3.37× |
| Byte giả ngẫu nhiên | 16 MiB | 131.01 | 131.38 | 72.69 | 42.94 | 32.67 | 4.01× |
| Văn bản lặp | 64 MiB | 381.59 | 354.86 | 205.66 | 119.93 | 97.48 | 3.91× |
| Byte giả ngẫu nhiên | 64 MiB | 515.95 | 526.29 | 286.05 | 169.64 | 121.01 | 4.26× |

Bản `Tuần tự` và `OpenMP 1` cùng đọc payload vào RAM và giải mã 1 lượt nên thời gian gần như trùng khớp (ví dụ 16 MiB văn bản: `91.03` vs `91.10` ms). So với bản cũ quét 2 lượt (`16 MiB` văn bản: `296.09` ms tuần tự / `101.41` ms `OMP 4`), bản mới nhanh hơn **3.75×** ở chế độ song song và vượt qua trần Amdahl `< 2×`.

### Nén (đếm tần suất + mã hóa Prefix-Sum)

Trung vị của 5 lượt cho cả `Tuần tự` (`1×n` tại commit `ab72ce3`) và `OpenMP 1/2/4/8`, đơn vị ms (bao gồm khởi chạy tiến trình, đọc và ghi file). Mọi cấu hình đều tạo ra file `.huf` giống nhau từng byte (`cmp` = 0).

| Dữ liệu | Kích thước | Tuần tự | OpenMP 1 | OpenMP 2 | OpenMP 4 | OpenMP 8 | Tăng tốc (p=8 / seq) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Văn bản lặp | 1 MiB | 7.04 | 7.35 | 6.83 | 5.11 | 4.77 | 1.48× |
| Byte giả ngẫu nhiên | 1 MiB | 8.94 | 8.57 | 8.22 | 6.13 | 5.30 | 1.69× |
| Văn bản lặp | 16 MiB | 73.47 | 73.65 | 64.45 | 37.60 | 28.01 | 2.62× |
| Byte giả ngẫu nhiên | 16 MiB | 101.97 | 101.20 | 90.05 | 55.05 | 40.92 | 2.49× |
| Văn bản lặp | 64 MiB | 283.04 | 283.55 | 240.49 | 137.19 | 110.04 | 2.57× |
| Byte giả ngẫu nhiên | 64 MiB | 385.59 | 383.18 | 333.35 | 189.38 | 129.44 | 2.98× |

Sau khi TV1 sửa `count_freq_seq` về 1 lượt (`51f7426`), `Tuần tự` và `OpenMP 1` gần như trùng khớp (ví dụ `64 MiB` văn bản: `283.04` vs `283.55` ms), cho phép so sánh tăng tốc nén công bằng hoàn toàn (đạt **2.49× – 2.98×** ở 8 luồng tính cả I/O đĩa).
