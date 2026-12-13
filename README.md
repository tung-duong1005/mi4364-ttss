# MI4364 — Tính toán song song

Nhóm 12 cài đặt hai bài toán bằng C11 để so sánh cách chạy tuần tự và song song trên CPU với OpenMP.

| Bài toán | Phần chạy song song | Cách kiểm chứng |
| --- | --- | --- |
| [A1 – Tích vô hướng](#a1--tích-vô-hướng-tuần-tự-và-openmp) | Chia các cặp phần tử cho các luồng, gộp tổng bằng `reduction` | So với đáp án tính tay trong sai số cho phép |
| [Nén và giải nén Huffman](#huffman-theo-khối) | Đếm tần suất, tính số bit, mã hóa và giải mã theo khối 64 KiB | So từng byte của file khôi phục với file gốc |

[Biên dịch](#biên-dịch) · [Chạy kiểm thử](#chạy-kiểm-thử) · [Kết quả đo](#kết-quả-đo-trên-apple-m2) · [Phân công](huffman/PHAN_CONG.md)

## Chuẩn bị

Các lệnh bên dưới dùng Bash hoặc Zsh trên Linux và macOS. Cần Git và trình biên dịch C11 hỗ trợ OpenMP. Python 3.9 trở lên dùng cho phần sinh dữ liệu Huffman và tổng hợp số đo.

- **Linux** dùng GCC có OpenMP. Trên Ubuntu hoặc Debian, có thể cài bằng `sudo apt install git build-essential python3`.
- **macOS** dùng Apple Clang trong Command Line Tools và thư viện OpenMP. Cài công cụ bằng `xcode-select --install` nếu cần, sau đó chạy `brew install libomp` với Homebrew.

```bash
git clone https://github.com/tung-duong1005/mi4364-ttss.git
cd mi4364-ttss
```

## Biên dịch

Chọn **một** trong hai cách bên dưới. Chạy từ thư mục gốc `mi4364-ttss/`. Các lệnh tạo chương trình đo A1, bộ nén Huffman và ba chương trình kiểm thử trong `build/`.

### Linux với GCC

```bash
mkdir -p build

gcc -O3 -std=c11 -Wall -Wextra -fopenmp \
  vector/dot_product.c vector/dot_product_benchmark.c -o build/dot_product_benchmark
gcc -O3 -std=c11 -Wall -Wextra -fopenmp \
  vector/dot_product.c vector/test/test_dot_product.c -lm -o build/test_dot_product

gcc -O3 -std=c11 -Wall -Wextra -fopenmp -Ihuffman/include \
  huffman/src/main.c huffman/src/huffman_core.c huffman/src/huffman_io.c -o build/huffman
gcc -O3 -std=c11 -Wall -Wextra -fopenmp -Ihuffman/include \
  huffman/test/test_huffman_core.c huffman/src/huffman_core.c -o build/test_huffman_core
gcc -O3 -std=c11 -Wall -Wextra -fopenmp -Ihuffman/include \
  huffman/test/test_huffman_io.c huffman/src/huffman_core.c huffman/src/huffman_io.c \
  -o build/test_huffman_io
```

### macOS với Apple Clang và libomp

```bash
mkdir -p build
omp_dir="$(brew --prefix libomp)"

clang -O3 -std=c11 -Wall -Wextra -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  vector/dot_product.c vector/dot_product_benchmark.c \
  -L"$omp_dir/lib" -lomp -o build/dot_product_benchmark
clang -O3 -std=c11 -Wall -Wextra -Xpreprocessor -fopenmp -I"$omp_dir/include" \
  vector/dot_product.c vector/test/test_dot_product.c \
  -L"$omp_dir/lib" -lomp -lm -o build/test_dot_product

clang -O3 -std=c11 -Wall -Wextra -Xpreprocessor -fopenmp -I"$omp_dir/include" -Ihuffman/include \
  huffman/src/main.c huffman/src/huffman_core.c huffman/src/huffman_io.c \
  -L"$omp_dir/lib" -lomp -o build/huffman
clang -O3 -std=c11 -Wall -Wextra -Xpreprocessor -fopenmp -I"$omp_dir/include" -Ihuffman/include \
  huffman/test/test_huffman_core.c huffman/src/huffman_core.c \
  -L"$omp_dir/lib" -lomp -o build/test_huffman_core
clang -O3 -std=c11 -Wall -Wextra -Xpreprocessor -fopenmp -I"$omp_dir/include" -Ihuffman/include \
  huffman/test/test_huffman_io.c huffman/src/huffman_core.c huffman/src/huffman_io.c \
  -L"$omp_dir/lib" -lomp -o build/test_huffman_io
```

## Chạy kiểm thử

```bash
./build/test_dot_product
./build/test_huffman_core
./build/test_huffman_io
```

| Bộ kiểm thử | Kết quả mong đợi |
| --- | --- |
| [A1](vector/test/test_dot_product.c) | 5 ca đạt với bản tuần tự và OpenMP 1, 2, 4 luồng. Chương trình in một dòng `PASS` |
| [Huffman core](huffman/test/test_huffman_core.c) | 4 nhóm đạt, gồm đếm tần suất, cây rỗng và một ký hiệu, độ dài mã, mã hóa rồi giải mã |
| [Huffman I/O](huffman/test/test_huffman_io.c) | 10 nhóm đạt, gồm các file nhỏ, file 200.000 byte chia thành 4 khối và nhóm 5 ca file hỏng |

Giữ `assert` hoạt động khi chạy test A1 và Huffman core. Cờ `-DNDEBUG` sẽ loại bỏ các phép so sánh này.

## A1 – Tích vô hướng tuần tự và OpenMP

Với hai vector cùng độ dài `N`, chương trình tính tổng các tích `a[i] × b[i]`. Ví dụ, `[1, 2, 3] · [4, 5, 6] = 4 + 10 + 18 = 32`. Trong bản OpenMP, mỗi luồng có tổng riêng và OpenMP gộp các tổng bằng `reduction(+:result)`. Việc thay đổi thứ tự cộng số thực có thể làm khác các chữ số cuối. Bộ test nhỏ dùng sai số tuyệt đối dưới `1e-9`. [Mã tính tích vô hướng](vector/dot_product.c)

Chạy `./build/dot_product_benchmark [N [p]]` với `N` là số phần tử mỗi vector. Bỏ cả hai tham số sẽ chạy tuần tự với 10 triệu phần tử. Bỏ `p` hoặc đặt `p = 0` để chạy tuần tự. Giá trị dương yêu cầu OpenMP dùng `p` luồng, kể cả khi `p = 1`.

```bash
./build/dot_product_benchmark 1000000 0
./build/dot_product_benchmark 1000000 4
tail -n 2 sample.csv
```

Chương trình sinh `a[i] = (i % 100) × 0,01` và `b[i] = (i % 37) × 0,02`, chạy làm nóng một lượt rồi ghi thêm một dòng vào `sample.csv` ở thư mục hiện tại. Hai lệnh trên lần lượt tạo dòng `seq` và `par`.

- `n`, `mode`, `threads` mô tả kích thước và cấu hình. Bản tuần tự ghi 1. Bản OpenMP ghi số luồng yêu cầu, có thể khác số luồng thực tế nếu môi trường giới hạn tài nguyên.
- `init_time`, `compute_time`, `total_time` có đơn vị **giây**. Tổng của từng lượt bằng thời gian cấp phát và khởi tạo cộng thời gian tính. Lượt làm nóng và ghi CSV nằm ngoài phép đo.
- `result` là tích vô hướng. Trường này được ghi với sáu chữ số thập phân.

## Huffman theo khối

Bộ nén dùng cùng một cây Huffman cho toàn bộ file. Bản OpenMP đếm tần suất bằng bảng riêng của từng luồng, tính số bit của mỗi khối rồi mã hóa vào các vùng nhớ riêng. Bảng độ dài bit trong `.huf` cho phép các luồng giải mã độc lập và khôi phục đúng thứ tự byte.

Để thử cả hai chế độ, tạo một đầu vào 1 MiB gồm 16 khối, nén hai lần rồi kiểm tra cả hai cách giải nén. Mỗi lần chạy đoạn lệnh này sẽ dùng thư mục tạm mới.

```bash
demo_dir=$(mktemp -d)
python3 huffman/scripts/generate_data.py --output-dir "$demo_dir" --sizes-mib 1 --seed 4364
input="$demo_dir/text_1mib.bin"

./build/huffman compress "$input" "$demo_dir/seq.huf" seq
./build/huffman compress "$input" "$demo_dir/omp.huf" omp 4
cmp "$demo_dir/seq.huf" "$demo_dir/omp.huf"

./build/huffman decompress "$demo_dir/omp.huf" "$demo_dir/seq.bin" seq
./build/huffman decompress "$demo_dir/seq.huf" "$demo_dir/omp.bin" omp 4
cmp "$input" "$demo_dir/seq.bin"
cmp "$input" "$demo_dir/omp.bin"
```

Mỗi lần `cmp` thành công sẽ trả mã thoát 0 và không in nội dung. Khi chạy trên dữ liệu riêng, hãy chọn đường dẫn đầu ra mới vì chương trình mở file đích ở chế độ ghi đè. [Cú pháp, định dạng .huf và cách đo Huffman](huffman/README.md)

## Kết quả đo trên Apple M2

Các số dưới đây là trung vị từ thí nghiệm của nhóm trên Apple M2, 8 lõi CPU và 16 GB RAM. Hệ số tăng tốc `Sₚ = T_tuần_tự / Tₚ` dùng cùng đầu vào và cùng phạm vi đo. Hiệu suất song song `Eₚ = Sₚ / p`.

| Tác vụ | Đầu vào | Số luồng OpenMP | Tuần tự (ms) | OpenMP (ms) | Tăng tốc |
| --- | --- | ---: | ---: | ---: | ---: |
| A1, riêng phần tính | 10 triệu phần tử | 4 | 8,675 | 2,532 | 3,43× |
| A1, khởi tạo và tính | 10 triệu phần tử | 4 | 16,869 | 10,738 | 1,57× |
| Nén Huffman, cả đọc và ghi | 64 MiB byte giả ngẫu nhiên | 8 | 385,59 | 129,44 | 2,98× |
| Giải nén Huffman, cả đọc và ghi | Cùng file nén từ đầu vào trên | 8 | 515,95 | 121,01 | 4,26× |

Ở A1, phần khởi tạo vẫn chạy tuần tự nên mức tăng tốc toàn bài thấp hơn mức tăng tốc riêng phần tính. Với Huffman, cùng một đầu vào có thể cho mức tăng tốc khi nén và giải nén khác nhau. Với đầu vào 64 MiB, file văn bản lặp giảm 44,54% dung lượng, còn mẫu giả ngẫu nhiên tăng 10.256 byte do phần đầu file. [Đối chiếu kích thước và kết quả khôi phục](huffman/README.md#dung-lượng-và-độ-chính-xác)

- [Phương pháp đo và 288 mẫu A1](vector/benchmark_results/README.md)
- [Thời gian nén và giải nén Huffman với 1, 2, 4 và 8 luồng](huffman/README.md#số-đo-tích-hợp)

## Cấu trúc và tài liệu

| Đường dẫn | Nội dung |
| --- | --- |
| [vector/](vector/) | Hai hàm tính tích vô hướng, chương trình đo, test và CSV kết quả |
| [huffman/src/](huffman/src/) | Giao diện dòng lệnh, đếm tần suất, dựng cây, mã hóa và giải mã |
| [huffman/include/](huffman/include/) | Kiểu dữ liệu và khai báo hàm |
| [huffman/test/](huffman/test/) | Test thuật toán và test đọc ghi file |
| [huffman/scripts/](huffman/scripts/) | Sinh dữ liệu văn bản lặp và byte giả ngẫu nhiên |
| [huffman/benchmark/](huffman/benchmark/) | Mã đo theo từng giai đoạn đang tích hợp. [Tình trạng và cách đo hiện tại](huffman/README.md#đo-thời-gian) |
| [Quy ước Huffman](huffman/RULES.md) | Giao diện, quy tắc dựng cây và bố cục file nén |
| [Phân công](huffman/PHAN_CONG.md) | Trách nhiệm từng thành viên và tài liệu tham khảo |
| [Nhật ký sử dụng AI](AI_USAGE.md) | Các lần sử dụng công cụ hỗ trợ đã ghi nhận |

## Nhóm 12

| Thành viên | MSSV | Phần việc chính |
| --- | --- | --- |
| TV1 – Trương Tùng Dương | `202418885` | Đếm tần suất, cây và bảng mã Huffman, thực nghiệm |
| TV2 – Đỗ Quang Minh | `202418948` | A1, đọc ghi file, mã hóa và giải mã theo khối, sinh dữ liệu và kiểm chứng |
