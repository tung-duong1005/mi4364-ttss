# Quy ước kỹ thuật – Dự án Nén dữ liệu Huffman (C & OpenMP)

Tài liệu này chốt các giao diện, quy ước thuật toán và định dạng file giữa **TV1 (Trương Tùng Dương)** và **TV2 (Đỗ Quang Minh)** để hai thành viên có thể phát triển song song và tích hợp không xung đột.

## 1. Ngôn ngữ, trình biên dịch & cờ tối ưu

* **Ngôn ngữ:** C11 (`-std=c11`)

* **Thư viện song song:** OpenMP (`-fopenmp`)

* **Lệnh biên dịch chuẩn:**

  ```bash
  gcc -O3 -std=c11 -fopenmp -Wall -Wextra src/main.c src/huffman_core.c src/huffman_io.c -o huffman
  ```

## 2. Quy ước cấu trúc dữ liệu (Data Structures)

Để đảm bảo hiệu năng OpenMP, tránh rò rỉ bộ nhớ và tương thích giữa hai phần mã nguồn, hai thành viên tuân thủ các cấu trúc dữ liệu sau:

1. **Dữ liệu đầu vào/đầu ra (Byte Buffer):**
   * Toàn bộ nội dung file được quản lý dưới dạng mảng một chiều `uint8_t *buffer` kết hợp biến kích thước `size_t size` (không dùng kiểu `char` có dấu để tránh lỗi chỉ số âm khi truy cập `freq[data[i]]`).
2. **Bảng tần suất (Frequency Table):**
   * Dùng mảng tĩnh `uint64_t freq[256]` khởi tạo toàn `0` (tránh tràn số với file lớn hàng trăm MB/GB).
   * Trong hàm OpenMP (`count_freq_omp`), mỗi luồng dùng một mảng đếm cục bộ riêng (có đệm padding hoặc cấp phát tách biệt theo cache line 64 byte) để tránh *race condition* và *false sharing*, sau đó cộng dồn vào `freq[256]`.
3. **Hàng đợi ưu tiên (Min-Heap) cho cây Huffman:**
   * Cài đặt bằng mảng tĩnh con trỏ `HuffmanNode *heap[512]` (tối đa 256 nút lá + 255 nút trong = 511 nút) kèm biến `int size`. Không cần `realloc` động trong quá trình dựng cây.
4. **Cây Huffman & Bảng mã (Huffman Tree & Code Table):**
   * Cây nhị phân cấp phát động (`malloc`/`free`), giải phóng tập trung qua hàm `free_huffman_tree()`.
   * Bảng mã gồm 256 phần tử `HuffmanCode codes[256]`, lưu mảng bit rời `uint8_t bits[256]` để an toàn tuyệt đối ngay cả khi cây lệch sâu hơn 64 mức.
5. **Bộ đệm đọc/ghi bit (`BitWriter` & `BitReader`):**
   * Sử dụng cấu trúc quản lý luồng bit ghi ra mảng byte `uint8_t *out_buf` (hoặc `FILE *`) với biến tích lũy `uint8_t bit_buffer` (8 bit) và bộ đếm `int bit_count` (0..7), ghi theo thứ tự **MSB trước** (bit cao nhất vào trước).

## 3. Hợp đồng giao diện (`include/huffman.h`)

Hai thành viên dùng chung chính xác các kiểu dữ liệu và chữ ký hàm sau:

```c
#ifndef HUFFMAN_H
#define HUFFMAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct HuffmanNode {
    uint8_t symbol;              // Giá trị byte (0..255), chỉ có nghĩa ở nút lá
    uint64_t freq;               // Tần suất xuất hiện
    struct HuffmanNode *left;
    struct HuffmanNode *right;
    uint32_t order;              // Thứ tự tạo nút để tie-breaking nhất quán
} HuffmanNode;

typedef struct {
    uint8_t bits[256];           // Mỗi phần tử là 0 hoặc 1, tránh tràn 64-bit khi cây sâu > 64 mức
    uint16_t length;             // Độ dài mã bit thực tế (0..255)
} HuffmanCode;

// ===== Các hàm đếm tần suất, dựng cây & sinh mã (src/huffman_core.c) =====
void count_freq_seq(const uint8_t *data, size_t size, uint64_t freq[256]);
void count_freq_omp(const uint8_t *data, size_t size, uint64_t freq[256], int num_threads);

HuffmanNode *build_huffman_tree(const uint64_t freq[256]);
void generate_codes(const HuffmanNode *root, HuffmanCode codes[256]);
void free_huffman_tree(HuffmanNode *root);

// ===== Các hàm nén/giải nén file & xử lý bit (src/huffman_io.c) =====
bool compress_file(const char *input_path, const char *output_path,
                   const char *mode, int num_threads);
bool decompress_file(const char *input_path, const char *output_path);
bool decompress_file_omp(const char *input_path, const char *output_path, int num_threads);

#endif // HUFFMAN_H
```

## 4. Quy ước thuật toán & Trường hợp biên

1. **Quy ước nhánh:** Rẽ trái = bit `0`, rẽ phải = bit `1`.
2. **Quy tắc đồng tần suất (Tie-breaking):** Khi so sánh 2 nút trong Min-Heap:
   * Ưu tiên `freq` nhỏ hơn.
   * Nếu `freq` bằng nhau, ưu tiên nút có `order` nhỏ hơn.
   * Nút lấy ra đầu tiên làm `left`, nút thứ hai làm `right`.
   * *Mục đích:* Đảm bảo lúc nén và lúc giải nén luôn dựng ra **cùng một cây Huffman duy nhất**.
3. **File rỗng (`size == 0`):**
   * `build_huffman_tree` trả về `NULL`.
   * File nén chỉ ghi phần Header với `original_size = 0`, không có payload.
   * Khi giải nén, thấy `original_size == 0` thì tạo file đích rỗng và kết thúc ngay.
4. **File chỉ có 1 loại byte duy nhất (ví dụ: 1000 byte `'A'`):**
   * `build_huffman_tree` tạo thêm 1 nút cha giả có `left = only_leaf`, `right = NULL` để ký tự đó có mã `"0"` (độ dài 1 bit).
   * Nhờ vậy, bước nén và giải nén chạy bình thường mà không cần nhánh xử lý đặc biệt.

## 5. Định dạng file nén (`.huf`)

File nén gồm 2 phần liên tiếp theo định dạng nhị phân (Little-Endian):

| Thành phần | Kiểu dữ liệu | Kích thước | Mô tả |
| :--- | :--- | :--- | :--- |
| **Header – Kích thước gốc** | `uint64_t` | 8 byte | Tổng số byte của file gốc (`original_size`) |
| **Header – Bảng tần suất** | `uint64_t[256]` | 2048 byte | Tần suất của từng byte từ `0` đến `255` |
| **Payload – Luồng bit nén** | `uint8_t[]` | Thay đổi | Chuỗi bit mã Huffman gom theo byte (MSB trước), byte cuối đệm bit `0` nếu chưa đủ 8 bit |

Bản giải nén OpenMP đọc cùng định dạng `.huf`. Chương trình xác định vị trí bit bắt đầu và kết thúc của từng khối trong bộ nhớ trước khi cho các luồng giải mã độc lập. Mỗi khối ghi vào vùng đầu ra tương ứng theo đúng thứ tự byte gốc.
