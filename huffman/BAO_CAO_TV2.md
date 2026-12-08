# Định dạng file, kiểm thử và kiểm chứng Huffman

Đỗ Quang Minh (TV2)

## Định dạng file nén phân khối

Chương trình đọc đầu vào theo byte để xử lý được cả văn bản lẫn dữ liệu nhị phân. Để hỗ trợ **mã hóa song song (Prefix-Sum)** và **giải mã song song 1 lượt** mà vẫn bảo đảm file nén `seq` và `omp` giống nhau từng byte (độc lập số luồng), dữ liệu gốc được chia thành các khối cố định `65.536` byte (`64 KiB`). File `.huf` gồm phần đầu cố định `2.064` byte, bảng độ dài bit `8 × block_count` byte và phần dữ liệu nén gồm các khối căn biên byte. Mọi số nguyên trong phần đầu được ghi theo thứ tự little-endian.

| Vị trí tính từ đầu file | Kích thước | Nội dung |
| ---: | ---: | --- |
| 0 | 8 byte | Số byte của file gốc (`original_size`), kiểu `uint64_t` |
| 8 | 2.048 byte | 256 tần suất kiểu `uint64_t`, theo thứ tự giá trị byte từ 0 đến 255 |
| 2.056 | 4 byte | Cỡ khối gốc tối đa (`block_raw_size`, mặc định `65.536`; `0` nếu file rỗng), kiểu `uint32_t` |
| 2.060 | 4 byte | Số khối (`block_count = ceil(original_size / block_raw_size)`; `0` nếu file rỗng), kiểu `uint32_t` |
| 2.064 | `8 × block_count` byte | Số bit hợp lệ `block_bit_lengths[i]` của từng khối, kiểu `uint64_t` |
| `2.064 + 8 × block_count` | Thay đổi | Các khối mã Huffman nối tiếp (MSB trước), mỗi khối căn biên byte và đệm bit `0` ở cuối nếu chưa tròn byte |

Bộ giải nén đọc kích thước gốc, bảng tần suất và bảng độ dài bit; kiểm tra tổng tần suất và giới hạn độ dài từng khối; tính `byte_offset[i]` bằng Prefix-Sum của `ceil(bit_length / 8)`; nạp toàn bộ payload vào RAM và từ chối nếu file bị cắt cụt hoặc dư byte rác. File rỗng chỉ có `2.064` byte phần đầu. Chi phí bảng chỉ mục khối trên file `16 MiB` (`256` khối) chỉ chiếm `2.056` byte (~`0,012%`). [Quy ước định dạng](RULES.md)

## Song song hóa mã hóa và giải mã

- **Mã hóa (`build_encoded_payload`):** Thực hiện theo 3 bước Prefix-Sum: (1) đếm số bit hợp lệ của từng khối song song, (2) cộng dồn tuần tự ra `byte_offset[i]` căn biên byte (không cần khóa tại byte ranh giới), và (3) mã hóa song song từng khối vào các lát bộ nhớ rời nhau rồi ghi một lần ra file bằng `fwrite`.
- **Giải mã (`decode_payload`):** Cả bản tuần tự (`seq`) lẫn bản OpenMP (`omp`) đều nạp payload vào RAM và giải mã **1 lượt duy nhất** (loại bỏ hoàn toàn lượt quét tuần tự `index_payload` trước đây). Ở chế độ `omp`, các luồng nhận khối theo `schedule(guided) nowait` (cân bằng tốt trên CPU lõi lai P+E), kiểm tra bit đệm `0` cho từng khối và tự tích lũy `local_freq[256]` để gộp đối chiếu với Header.

## Kiểm thử bằng dữ liệu nhỏ và đa khối

Bộ kiểm thử chạy với cả chế độ nén tuần tự và OpenMP. Mỗi file nén được giải bằng bản tuần tự và bản OpenMP ở cấu hình 1, 3 và 8 luồng. Dữ liệu khôi phục được so từng byte với đầu vào.

| Ca kiểm thử | Kết quả cần kiểm |
| --- | --- |
| File rỗng | Chỉ có `2.064` byte phần đầu và khôi phục đúng `0` byte |
| File gồm 9 byte `A` | Dữ liệu nén là `00 00` (`bit_length = 9`), tổng file là `2.074` byte và khôi phục đủ `9` byte |
| Dữ liệu đồng tần suất (`ABABABAB`) | Mã `A=0, B=1`, payload `0x55` (`bit_length = 8`), tổng file là `2.073` byte |
| File nhị phân | Khôi phục đủ dữ liệu, gồm cả các giá trị byte ngoài văn bản thông thường |
| Dữ liệu đa khối (`200.000` byte, 4 khối) | File nén `seq` và `omp` (1, 3, 8 luồng) giống nhau từng byte; giải nén khớp 100% |
| 5 ca file nén hỏng | Bit đệm sai (khối đơn & khối giữa), dư byte rác, cắt cụt payload, sai `bit_length` đều báo lỗi và giữ nguyên file đích đang có |

Kết quả trên bản tích hợp với core của TV1 đạt **10/10 nhóm kiểm thử**, biên dịch sạch với `-O3 -std=c11 -Wall -Wextra -Werror`. [Mã kiểm thử](test/test_huffman_io.c)

## Kiểm chứng trên dữ liệu thí nghiệm

Bộ dữ liệu gồm văn bản lặp và byte giả ngẫu nhiên, mỗi loại có ba cỡ `1`, `16` và `64 MiB` (seed `4364`). Với cả 6 đầu vào:
- File nén `seq`, `omp 1`, `omp 4` và `omp 8` giống nhau từng byte qua `cmp`.
- Giải nén bằng `seq` và `omp` ở `1`, `2`, `4`, `8` luồng cho cả **30/30** kết quả khớp từng byte với file gốc qua `cmp`.

Trên Apple M2 (8 lõi, `-O3`, tích hợp core TV1 `ab72ce3` đã dùng đếm `1×n`), thời gian `seq` và `omp 1` tương đương nhau ở cả nén lẫn giải nén (`16 MiB` văn bản: giải nén `91,03` vs `91,10 ms`; nén `73,47` vs `73,65 ms`). Với 8 luồng (tính cả I/O đĩa), giải nén tăng tốc **3,37× – 4,26×**, còn nén tăng tốc **2,49× – 2,98×** (16–64 MiB). [Phương pháp đo và bảng kết quả](README.md#số-đo-tích-hợp)
