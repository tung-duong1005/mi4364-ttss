# MI4364 — Tính toán song song

Mã nguồn bài tập lớn tính toán tuần tự và song song bằng C.

## 1. Các chương trình

| Chương trình | Mô tả | Phương pháp |
|---|---|---|
| `vector/dot_product_sequential.c` | Tính tích vô hướng của hai vector | Tuần tự |

## 2. Cấu trúc thư mục

- `vector/`: mã nguồn các bài toán về vector.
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

### Tích vô hướng tuần tự

Biên dịch:

```powershell
gcc -std=c11 -Wall -Wextra vector/dot_product_sequential.c -o vector/dot_product_sequential.exe
```

Chạy trên Windows PowerShell:

```powershell
.\vector\dot_product_sequential.exe
```

## 5. Dữ liệu và kết quả

### Cách cung cấp dữ liệu

Hai vector được khai báo trực tiếp trong hàm `main` của file
`vector/dot_product_sequential.c`.

Để thử dữ liệu khác, sửa các phần tử của hai mảng `a` và `b`,
sau đó biên dịch và chạy lại. Hai vector phải có cùng số phần tử.

### Kết quả mong đợi

Tích vô hướng:

```text
1 × 4 + 2 × 5 + 3 × 6 = 32
```

Nếu chương trình in kết quả với hai chữ số sau dấu thập phân:

```text
Tích vô hướng: 32.00
```

## 6. Tác giả

- Họ tên: Trương Tùng Dương