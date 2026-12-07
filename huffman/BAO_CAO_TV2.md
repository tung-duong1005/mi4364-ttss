# Định dạng file, kiểm thử và kiểm chứng Huffman

Đỗ Quang Minh (TV2)

## Định dạng file nén

Chương trình đọc đầu vào theo byte để xử lý được cả văn bản lẫn dữ liệu nhị phân. File `.huf` gồm phần đầu cố định 2.056 byte và phần dữ liệu nén có độ dài thay đổi. Các số nguyên trong phần đầu được ghi theo thứ tự little-endian.

| Vị trí tính từ đầu file | Kích thước | Nội dung |
| ---: | ---: | --- |
| 0 | 8 byte | Số byte của file gốc, kiểu `uint64_t` |
| 8 | 2.048 byte | 256 tần suất kiểu `uint64_t`, theo thứ tự giá trị byte từ 0 đến 255 |
| 2.056 | Thay đổi | Các mã Huffman nối tiếp, ghi từ bit cao xuống bit thấp trong mỗi byte |

Bộ giải nén đọc kích thước gốc và bảng tần suất, kiểm tra tổng tần suất rồi dựng lại cây bằng cùng quy tắc xử lý các nút đồng tần suất của bộ nén. Kích thước gốc cho biết khi nào đã khôi phục đủ dữ liệu. Nếu mã cuối kết thúc giữa một byte, các bit thấp còn lại của byte đó được đệm bằng 0. File rỗng chỉ có phần đầu. [Quy ước định dạng](RULES.md)

## Kiểm thử bằng dữ liệu nhỏ

Bộ kiểm thử chạy với cả chế độ nén tuần tự và OpenMP. Mỗi file nén được giải bằng bản tuần tự và bản OpenMP ở cấu hình yêu cầu 1, 3 và 8 luồng. Dữ liệu khôi phục được so từng byte với đầu vào.

| Ca kiểm thử | Kết quả cần kiểm |
| --- | --- |
| File rỗng | Chỉ có phần đầu và khôi phục đúng 0 byte |
| File gồm 9 byte `A` | Dữ liệu nén là `00 00`, kích thước cả file là 2.058 byte và khôi phục đủ 9 byte |
| Dữ liệu đồng tần suất | Các mã vẫn xác định theo quy tắc xử lý nút đồng tần suất và được đóng gói đúng thứ tự bit |
| File nhị phân | Khôi phục đủ dữ liệu, gồm cả các giá trị byte ngoài văn bản thông thường |
| File nén có bit đệm sai | Hai bộ giải nén đều báo lỗi và giữ nguyên file đích đang có |

Kết quả trên bản tích hợp với core của TV1 là 9 nhóm kiểm thử đạt, gồm 8 nhóm hợp lệ và một nhóm kiểm tra lỗi bit đệm. [Mã kiểm thử](test/test_huffman_io.c)

## Kiểm chứng trên dữ liệu thí nghiệm

Bộ dữ liệu gồm văn bản lặp và byte giả ngẫu nhiên, mỗi loại có ba cỡ 1, 16 và 64 MiB. Với cả sáu đầu vào, file nén tuần tự và file nén OpenMP 4 luồng giống nhau từng byte. Khi giải cùng file nén bằng bản tuần tự và OpenMP ở 1, 2, 4 và 8 luồng, cả 30 kết quả đều khớp từng byte với file gốc qua `cmp`. [Lệnh sinh dữ liệu và bảng SHA-256](README.md#bộ-dữ-liệu-bàn-giao-cho-tv1)

Hai bộ giải nén đọc cùng định dạng. Bộ giải nén OpenMP quét luồng bit một lượt để tìm ranh giới mã, sau đó giải mã các khối độc lập vào các vùng đầu ra riêng. Thời gian giải nén OpenMP trong phép đo tích hợp bao gồm lượt quét này. Việc so file bằng `cmp` được thực hiện ngoài khoảng bấm giờ. [Phương pháp đo và bảng kết quả](README.md#số-đo-tích-hợp)
