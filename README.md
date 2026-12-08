# MI4364 — Tính toán song song

Mã nguồn bài tập lớn tính toán tuần tự và song song bằng C.

## 1. Các chương trình

| Chương trình | Mô tả | Phương pháp |
|---|---|---|
| `vector/dot_product.c` | Bài A1 – Tính tích vô hướng của hai vector | Tuần tự, OpenMP |
| `huffman/src/main.c` | Nén và giải nén dữ liệu Huffman theo khối | Tuần tự, OpenMP |

## 2. Cấu trúc thư mục

- `vector/`: mã nguồn, kiểm thử và kết quả đo bài toán tích vô hướng (A1).
- `huffman/`: mã nguồn nén/giải nén Huffman — xem [hướng dẫn chạy](huffman/README.md), [quy ước kỹ thuật](huffman/RULES.md) và [phân công](huffman/PHAN_CONG.md).
- `.gitignore`: cấu hình bỏ qua các file sinh ra khi biên dịch.
- `README.md`: giới thiệu và hướng dẫn sử dụng.

## 3. Yêu cầu môi trường

- Trình biên dịch GCC hỗ trợ C11.
- Terminal để biên dịch và chạy chương trình.

Kiểm tra GCC:

```powershell
gcc --version
```

## 4. Biên dịch và chạy

Chạy các lệnh sau tại thư mục gốc của repo.

### A1 – Tích vô hướng tuần tự và OpenMP

Biên dịch chương trình đo và bộ kiểm thử bằng GCC có hỗ trợ OpenMP.

```bash
gcc -O3 -std=c11 -Wall -Wextra -fopenmp \
  vector/dot_product.c vector/dot_product_benchmark.c -o dot_product_benchmark
gcc -O3 -std=c11 -Wall -Wextra -fopenmp \
  vector/dot_product.c vector/test/test_dot_product.c -lm -o test_dot_product
./test_dot_product
```

Trên macOS với Apple Clang và Homebrew `libomp`, dùng các cờ OpenMP như trong [hướng dẫn Huffman](huffman/README.md#biên-dịch-và-chạy-test), thay phần tên nguồn và tên chương trình bằng các tệp của A1 ở trên.

## 5. Dữ liệu và kết quả

### Chạy chương trình đo A1

Chương trình tự tạo hai vector theo số phần tử được truyền vào. Tham số thứ hai là số luồng, trong đó `0` chọn bản tuần tự. Chạy không đối số sẽ đo bản tuần tự với 10 triệu phần tử.

```bash
./dot_product_benchmark 1000000 0
./dot_product_benchmark 1000000 4
```

Mỗi lần chạy thêm một hàng vào `sample.csv` trong thư mục hiện tại, gồm cấu hình, thời gian khởi tạo, thời gian tính, tổng thời gian và kết quả. Bộ kiểm thử có ca `[1, 2, 3] · [4, 5, 6] = 32` và so cả hai phiên bản với các kết quả tính tay. [Kết quả 288 lượt đo trên Apple M2](vector/benchmark_results/README.md)

## 6. Tác giả (Nhóm 12)

- Trương Tùng Dương – MSSV: `202418885` (TV1)
- Đỗ Quang Minh – MSSV: `202418948` (TV2)
