# Phân công bài Huffman

- TV1: Trương Tùng Dương
- TV2: Đỗ Quang Minh

## TV1 – Đếm tần suất và sinh mã Huffman

- Viết hai hàm đếm tần suất của 256 giá trị byte: một phiên bản tuần tự và một phiên bản song song dùng OpenMP. Bản song song dùng bảng đếm riêng cho mỗi luồng rồi cộng các bảng lại.
- Viết mã dựng cây Huffman từ bảng tần suất và sinh bảng mã cho từng byte. Quy định cách xử lý khi hai nút có cùng tần suất để bộ nén và bộ giải nén dựng được cùng một cây.
- Bàn giao kiểu dữ liệu và chữ ký các hàm đếm, dựng cây và sinh mã để TV2 tích hợp. Viết test cho tần suất và mã Huffman với dữ liệu nhỏ có đáp án tính tay.
- Viết script chạy thí nghiệm và tổng hợp thống kê. Ghi lại môi trường chạy, gồm CPU, hệ điều hành, trình biên dịch và số luồng. Dùng cùng bộ dữ liệu cho bản tuần tự và OpenMP, ghi riêng thời gian đếm và tổng thời gian nén, rồi vẽ biểu đồ so sánh.
- Chuẩn bị tài liệu PCAM và viết các mục báo cáo về thuật toán và kết quả thí nghiệm.

## TV2 – Nén và giải nén Huffman

- Viết mã đọc và ghi file nhị phân, xử lý việc đóng gói mã Huffman vào byte và đọc lại từng bit. Định nghĩa phần đầu file nén để lưu số byte gốc và bảng tần suất dùng khi giải nén.
- Viết luồng nén và giải nén dùng các hàm của TV1. Thêm lựa chọn đếm tuần tự hoặc OpenMP khi nén và cho phép nhập số luồng.
- Song song hóa bước giải mã luồng bit khi giải nén bằng OpenMP. Xác định vị trí bit bắt đầu và số byte đầu ra của từng khối để mỗi luồng giải mã độc lập. Ghép kết quả theo đúng thứ tự và so từng byte với bản giải nén tuần tự.
- Viết test nén rồi giải nén cho cả hai chế độ nén. So dữ liệu khôi phục với đầu vào theo từng byte, gồm file rỗng, file chỉ có một loại byte và file nhị phân.
- Viết lệnh biên dịch, nén, giải nén và chạy test trong README. Bàn giao cách chạy hai chế độ nén và tập file dùng chung để TV1 đo thời gian.
- Thực hiện bài A1 về tích vô hướng hai vector, gồm bản tuần tự, bản OpenMP, kiểm thử và đo thời gian. [Cách chạy A1 và kết quả](../README.md#a1--tích-vô-hướng-tuần-tự-và-openmp)
- Viết script sinh dữ liệu lớn và bàn giao cho TV1 chạy thí nghiệm.
- Viết các mục báo cáo về định dạng file, kiểm thử và kiểm chứng kết quả.

## Phần chung – Lý thuyết cần nắm

- **Bảng tần suất và nén không mất dữ liệu.** Đọc cách đếm số lần xuất hiện của mỗi giá trị byte từ 0 đến 255. Hiểu vì sao chương trình phải khôi phục đúng từng byte sau giải nén và vì sao ký hiệu xuất hiện nhiều thường được gán mã ngắn hơn.
- **Cây Huffman và mã tiền tố.** Tìm hiểu cây nhị phân, hàng đợi ưu tiên lấy phần tử nhỏ nhất và cách lặp lại việc ghép hai nút có tần suất thấp nhất. Hiểu cách gán bit 0 và 1 trên nhánh, vì sao mã tiền tố giúp giải mã rõ ràng, và vì sao hai chương trình cần cùng quy tắc khi tần suất bằng nhau.
- **Bit, byte và định dạng file nén.** Đọc cách dùng `fread`, `fwrite`, phép dịch bit và mặt nạ bit. Nắm cách đóng gói chuỗi bit thành byte, xử lý các bit đệm ở byte cuối và dùng thông tin ở phần đầu file để dựng lại cây và biết khi nào giải mã đủ dữ liệu.
- **Đếm tần suất song song với OpenMP.** Đọc cách chia các lượt lặp bằng `parallel for`. Hiểu vì sao nhiều luồng cùng tăng một ô đếm có thể mất lượt cập nhật, và cách mỗi luồng đếm vào bảng riêng rồi cộng các bảng sau khi đếm xong.
- **Kiểm thử và đo thời gian.** Thử nén rồi giải nén, sau đó so từng byte. Đọc cách dùng `omp_get_wtime()` để đo thời gian thực trôi qua. So hai phiên bản trên cùng đầu vào và phân biệt thời gian riêng của bước đếm với tổng thời gian nén.

## Tài liệu tham khảo

- Xem cách dựng cây và giải mã bằng cây nhị phân. [MIT OpenCourseWare – Lecture 17: Huffman Coding](https://ocw.mit.edu/courses/18-200-principles-of-discrete-applied-mathematics-spring-2024/resources/18200-lecture-17-version-4_mp4/)
- Đọc mục 19.2 về thuật toán Huffman và cách ghép hai nút có tần suất thấp nhất. [MIT OpenCourseWare – Compression and Huffman Coding](https://ocw.mit.edu/courses/6-046j-design-and-analysis-of-algorithms-spring-2012/388115265a456321c4a5d19dc9e05281_MIT6_046JS12_lec19.pdf#page=3)
- Đọc mục 6.7–6.8 về phép dịch và các phép toán bit. [GNU C Language Manual](https://www.gnu.org/software/c-intro-and-ref/manual/c-intro-and-ref.html)
- Xem cách đọc và ghi dữ liệu nhị phân theo khối bằng `fread` và `fwrite`. [GNU C Library – Block Input/Output](https://sourceware.org/glibc/manual/latest/html_node/Block-Input_002fOutput.html)
- Đọc cách OpenMP chia vòng lặp cho các luồng và đồng bộ khi vòng lặp kết thúc. [OpenMP 5.2 – Worksharing-Loop Constructs](https://openmp.org/spec-html/5.2/openmpse66.html)
- Xem cách dùng `omp_get_wtime()` để đo thời gian chạy. [OpenMP 5.2 – Timing Routines](https://www.openmp.org/wp-content/uploads/OpenMP-API-Specification-5-2.pdf#page=433)
