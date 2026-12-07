# Huffman tuần tự và OpenMP

Chạy các lệnh dưới đây từ thư mục `huffman/`. Chương trình dùng C11. Hai chế độ nén dùng chung cây Huffman, bảng mã và định dạng file. Khi nén, chế độ `omp` dùng OpenMP để đếm tần suất byte. Khi giải nén, chế độ `omp` giải mã các khối bit độc lập.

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
| Kích thước gốc | 8 byte | Số byte cần khôi phục, ghi little-endian |
| Bảng tần suất | 2.048 byte | 256 số nguyên 64 bit ghi little-endian, theo thứ tự byte 0–255 |
| Dữ liệu nén | Thay đổi | Chuỗi mã Huffman đóng gói theo thứ tự bit cao trước, đệm `0` ở cuối nếu cần |

Giải nén dùng bảng tần suất để dựng lại cây và dừng khi khôi phục đủ số byte gốc. [Quy ước kỹ thuật](RULES.md)

## Giải mã song song

Mã Huffman có độ dài thay đổi. Bản `omp` đọc payload vào bộ nhớ và quét theo cây Huffman để tìm vị trí bit bắt đầu và kết thúc của từng khối. Mỗi khối có số byte đầu ra đã xác định. OpenMP chia các khối cho các luồng, mỗi luồng ghi vào đúng vùng đầu ra của khối. Bản giải nén tuần tự và bản OpenMP đọc cùng định dạng `.huf`.

Thời gian giải nén cần tính cả lượt quét tìm ranh giới. Khi so ảnh hưởng của số luồng, dùng các cấu hình `omp` với cùng thuật toán và cách đọc dữ liệu.

## Kiểm thử và kiểm chứng

Bộ test nén với `seq` và `omp` trên file rỗng, file chỉ có 9 byte `A`, dữ liệu đồng tần suất và dữ liệu nhị phân. Với mỗi file nén, test giải nén bằng `seq` và `omp` ở cấu hình 1, 3 và 8 luồng yêu cầu, rồi so từng byte với đầu vào. Các ca có đáp án cho file `.huf` còn kiểm tra trực tiếp header và thứ tự bit. Một ca lỗi kiểm tra cả hai chế độ trả lỗi khi bit đệm khác `0`.

Ca 9 byte `A` phải tạo file nén dài 2.058 byte. Header chiếm 2.056 byte và 9 bit `0` được ghi thành hai byte `00 00`.

Để đo thời gian, dùng cùng file đầu vào và cùng bản biên dịch. Ghi riêng thời gian đếm tần suất và tổng thời gian nén. Khi đo giải nén, chạy các chế độ trên cùng file `.huf`.

## Số đo tích hợp

Chạy trên Apple M2 có 8 lõi CPU và 16 GB RAM, macOS 26.0.1, Apple Clang 17.0.0 và libomp 23.1.6, với cờ `-O3`. Phép đo dùng core TV1 trên `main` tại commit `ba4fac3`. Chạy làm nóng mỗi cấu hình trước khi đo, đổi thứ tự các cấu hình giữa các lượt và so kết quả giải nén với file gốc ngoài khoảng bấm giờ.

### Giải nén

Trung vị của 5 lượt, đơn vị ms. Thời gian bao gồm khởi chạy chương trình, đọc và ghi file, cũng như lượt quét tìm ranh giới khối trong chế độ OpenMP. Mỗi hàng dùng chung một file `.huf` cho cả năm cấu hình.

| Dữ liệu | Kích thước | Tuần tự | OpenMP 1 | OpenMP 2 | OpenMP 4 | OpenMP 8 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Văn bản lặp | 1 MiB | 19.26 | 10.93 | 9.29 | 8.33 | 8.30 |
| Byte giả ngẫu nhiên | 1 MiB | 25.38 | 16.27 | 12.85 | 11.25 | 11.68 |
| Văn bản lặp | 16 MiB | 296.09 | 159.09 | 122.14 | 101.41 | 110.80 |
| Byte giả ngẫu nhiên | 16 MiB | 389.18 | 223.97 | 173.08 | 150.28 | 145.48 |

Bản tuần tự đọc luồng bit từ file, còn bản OpenMP đọc payload vào bộ nhớ và quét thêm để lập ranh giới khối. Dùng cột OpenMP 1 làm mốc khi cần đánh giá tác động của số luồng trên cùng cách giải mã.

### Nén

Trung vị của 3 lượt nén trọn vẹn, đơn vị ms. Hai chế độ cho file nén giống nhau trong các ca đo.

| Dữ liệu | Kích thước | Tuần tự | OpenMP 4 |
| --- | ---: | ---: | ---: |
| Văn bản lặp | 1 MiB | 102.24 | 19.05 |
| Byte giả ngẫu nhiên | 1 MiB | 112.96 | 24.34 |
| Văn bản lặp | 16 MiB | 1603.20 | 251.97 |
| Byte giả ngẫu nhiên | 16 MiB | 1789.41 | 349.59 |

Hàm đếm tuần tự của core duyệt dữ liệu 256 lần. Hàm đếm OpenMP duyệt dữ liệu một lần rồi gộp các bảng đếm. Số đo nén thể hiện chênh lệch giữa hai triển khai hiện tại, bao gồm chênh lệch lượng công việc.
