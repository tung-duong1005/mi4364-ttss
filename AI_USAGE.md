## Lịch sử 

###  1 
- Thời gian: 1/12/2026
- Người sử dụng: Trương Tùng Dương
- Công cụ/mô hình: GPT 6.1 Sol Light
- Mục đích: tìm hiểu cấu trúc một file README.md tốt
- Prompt hoặc tóm tắt prompt: cấu trúc một file README.md tốt để hướng dẫn người dùng chạy chương trình
- Kết quả: cấu trúc theo README.md
- Phần đã sử dụng: giữ cấu trúc thư mục, yêu cầu môi trường và biên dịch
- Chỉnh sửa của nhóm: Thêm nội dung mục Dữ liệu và kết quả
- Đánh giá: cấu trúc rõ ràng, nội dung đạt yêu cầu
- Commit/issue liên quan: commit thứ ba

### 2

- **Thời gian:** 04/12/2026
- **Người sử dụng:** Đỗ Quang Minh
- **Công cụ/mô hình:** GPT-6.2 Sol Medium
- **Mục đích:** Kiểm tra hai hàm tích vô hướng có sẵn theo kế hoạch của nhóm.
- **Prompt hoặc tóm tắt prompt:** Hướng dẫn và hỗ trợ viết, chạy bộ test với dữ liệu nhỏ cho hai hàm tuần tự và song song.
- **Kết quả:** Cả 5 ca kiểm thử đều đạt trên macOS với OpenMP.
- **Phần đã sử dụng:** Mã kiểm thử và lệnh biên dịch do AI hỗ trợ.
- **Chỉnh sửa của nhóm:** Nhóm xác định trước cách kiểm thử: tạo thư mục `test/` riêng, dùng dữ liệu nhỏ và kiểm tra cả hai hàm. Minh yêu cầu bổ sung các ca sau khi chạy ca mẫu.
- **Đánh giá:** Bộ test kiểm tra được kết quả của từng hàm theo đáp án tính tay.
- **Commit/issue liên quan:** [Ca đầu tiên](https://github.com/tung-duong1005/mi4364-ttss/commit/ff1eabb2a7dd5f61d5c8f5827ca44f9c097695df), [các ca bổ sung](https://github.com/tung-duong1005/mi4364-ttss/commit/7e9b598f725573ca3add71a0dcc885e2f50b779f).

### 3

- **Thời gian:** 04/12/2026
- **Người sử dụng:** Đỗ Quang Minh
- **Công cụ/mô hình:** GPT-6.2 Sol Medium
- **Mục đích:** Lập bảng phân công bài Huffman cho hai thành viên và thống nhất phần lý thuyết cần đọc chung.
- **Prompt hoặc tóm tắt prompt:** Đề xuất cách chia việc để TV1 và TV2 đều viết mã và kiểm thử, kèm lý thuyết chung và tài liệu tham khảo. Trình bày theo định dạng Markdown để lưu trên GitHub.
- **Kết quả:** Có bảng phân công cho hai thành viên, danh sách các chủ đề cần đọc và 6 tài liệu tham khảo.
- **Phần đã sử dụng:** Bản phân công trong `huffman/PHAN_CONG.md` và liên kết đến file này trong `README.md`.
- **Chỉnh sửa của nhóm:** Minh yêu cầu chia lại để cả hai đều có phần viết mã và kiểm thử, dùng ký hiệu TV1 và TV2, bổ sung phần đọc chung và duyệt phương án lưu tài liệu riêng.
- **Đánh giá:** Bản phân công nêu rõ mỗi người viết và kiểm thử phần nào, cùng những nội dung cả hai cần nắm trước khi ghép mã.
- **Commit/issue liên quan:** [Thêm tài liệu phân công Huffman](https://github.com/tung-duong1005/mi4364-ttss/commit/ef9410160c2793424fd8170023832d75994a88c0).

### 4

- **Thời gian:** 04/12/2026
- **Người sử dụng:** Đỗ Quang Minh
- **Công cụ/mô hình:** GPT-6.2 Sol Medium
- **Mục đích:** Dùng AI hỗ trợ chạy chương trình đo thời gian tích vô hướng do thành viên nhóm viết.
- **Prompt hoặc tóm tắt prompt:** Review file đo thời gian, chạy chương trình và tổng hợp số đo cho bản tuần tự và bản OpenMP.
- **Kết quả:** AI hỗ trợ biên dịch, chạy kiểm thử và đo lặp ở ba kích thước dữ liệu. Thu được 288 mẫu đo trên máy Apple M2.
- **Phần đã sử dụng:** Bảng thời gian trung vị, hệ số tăng tốc và dữ liệu đo gốc.
- **Chỉnh sửa của nhóm:** Thành viên nhóm viết chương trình đo thời gian. Minh yêu cầu chạy kiểm tra và lưu kết quả vào repo.
- **Đánh giá:** Với 10 triệu phần tử, cấu hình 4 luồng cho thời gian tính thấp nhất trong các cấu hình đã thử, nhanh hơn bản tuần tự 3,43 lần.
- **Commit/issue liên quan:** [Báo cáo benchmark tích vô hướng](https://github.com/tung-duong1005/mi4364-ttss/commit/9b5ecd6405559133fdd16387b2b15117b66534cf).

### 5
- **Thời gian:** 05/12/2026
- **Người sử dụng:** Trương Tùng Dương
- **Công cụ/mô hình:** Gemini 4 Hydrogen 
- **Mục đích:** Dùng AI review hàm đếm song song tần suất xuất hiện
- **Prompt hoặc tóm tắt prompt:** Review hàm song song này và đưa ra phản biện
- **Kết quả:** Cần xử lý linh hoạt khi num_threads <= 0, cần kiểm tra trường hợp mảng freq truyền vào là NULL
- **Phần đã sử dụng:** Thêm điều kiện kiểm tra mảng freq. Khi num_threads <= 0, dùng omp_get_max_threads()
- **Đánh giá:** Chương trình sẽ an toàn hơn và tránh trường hợp hiểu sai kết quả khi người dùng nhập num_threads <=0
- **Commit/issue liên quan:** [Thêm tính năng đếm tần suất kí tự bản tuần tự và song song](https://github.com/tung-duong1005/mi4364-ttss/commit/156c1843af99527d57f110ab10c0fee2f0147905).
- ### 6
- **Thời gian:** 06/12/2026
- **Người sử dụng:** Trương Tùng Dương
- **Công cụ/mô hình:** Gemini 4 Hydrogen 
- **Mục đích:** Dùng AI hỗ trợ viết comment cho hàm build_huffman_tree()
- **Prompt hoặc tóm tắt prompt:** Viết comment cho hàm build_huffman_tree() tôi vừa viết
- **Kết quả:** Comment chuẩn Doxygen
- **Phần đã sử dụng:** Sử dụng comment do AI sinh
- **Đánh giá:** đầy đủ mục đích của hàm, đầu vào, đầu ra và cách hàm xử lý 
- **Commit/issue liên quan:** [Thêm hàm xây cây Huffman](https://github.com/tung-duong1005/mi4364-ttss/commit/8f56881d0b3e56d5d976098dabd162cfbdeec518).

### 7

- **Thời gian:** 07/12/2026
- **Người sử dụng:** Đỗ Quang Minh
- **Công cụ/mô hình:** GPT-6.2 Sol Medium
- **Mục đích:** Triển khai phần đọc và ghi file cho bài nén Huffman theo quy ước nhóm đã thống nhất.
- **Prompt hoặc tóm tắt prompt:** Mình phụ trách phần I/O và muốn dùng lại cây, bảng mã từ phần core. Khi nén, mình muốn ghi kích thước gốc và bảng tần suất vào header, sau đó ghi dữ liệu đã mã hóa. Khi giải nén, mình muốn đọc lại header để dựng cây và khôi phục đủ số byte gốc.
- **Kết quả:** AI hỗ trợ soạn `huffman_io.c` và chạy thử. Cả 12 lượt nén rồi giải nén đều khôi phục đúng dữ liệu đầu vào khi dùng bản core hiệu chỉnh tạm.
- **Phần đã sử dụng:** Hai hàm `compress_file()` và `decompress_file()` trong `huffman_io.c`.
- **Chỉnh sửa của nhóm:** Minh xác định luồng xử lý phần I/O, yêu cầu dùng chung giao diện và định dạng `.huf` của nhóm, rồi duyệt bản mã trước khi đưa lên GitHub.
- **Đánh giá:** Các ca thử xác nhận dữ liệu sau giải nén khớp từng byte với đầu vào. Kết quả tích hợp chính thức cần được kiểm tra lại với bản core hoàn chỉnh của nhóm.
- **Commit/issue liên quan:** [Thêm phần nén và giải nén Huffman](https://github.com/tung-duong1005/mi4364-ttss/commit/8fb744085c653161ba20abc5f73fae0a72ab0b88).
