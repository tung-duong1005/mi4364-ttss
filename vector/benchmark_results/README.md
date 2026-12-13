# Benchmark tích vô hướng trên Apple M2

## Môi trường và cách đo

- Ngày đo 04/12/2026. Máy Apple M2 có 8 lõi CPU và 16 GB RAM, chạy macOS 26.0.1.
- Apple Clang 17.0.0, Homebrew libomp 23.1.6 và cờ tối ưu `-O3`.
- Đo bản tuần tự và OpenMP 2, 4, 8 luồng cho 100.000, 1.000.000 và 10.000.000 phần tử. Mỗi cấu hình có 24 mẫu.
- Chương trình đo cục bộ gọi lại `run_once()` của phiên bản tại thời điểm đo. Trong mỗi lượt, các cấu hình dùng chung hai vector, có lượt làm nóng trước khi bấm giờ và đổi thứ tự chạy giữa các lượt.
- Kiểm tra số luồng thực tế trước phép đo. Cả 5 ca kiểm thử có sẵn đều đạt và 288 kết quả benchmark khớp với giá trị tham chiếu trong sai số tương đối `1e-9`.

## Kết quả trung vị

Bảng ghi thời gian theo mili giây. Hệ số tăng tốc phần tính là trung vị thời gian tính tuần tự chia cho trung vị thời gian tính của cấu hình tương ứng. Tổng thời gian được tính trên từng mẫu bằng thời gian khởi tạo cộng thời gian tính, rồi mới lấy trung vị.

| Số phần tử | Cấu hình | Khởi tạo (ms) | Tính toán (ms) | Khởi tạo + tính (ms) | Tăng tốc phần tính |
| ---: | --- | ---: | ---: | ---: | ---: |
| 100,000 | Tuần tự | 0.203 | 0.176 | 0.399 | 1.00× |
| 100,000 | 2 luồng | 0.203 | 0.099 | 0.310 | 1.78× |
| 100,000 | 4 luồng | 0.203 | 0.068 | 0.268 | 2.57× |
| 100,000 | 8 luồng | 0.203 | 0.107 | 0.315 | 1.65× |
| 1,000,000 | Tuần tự | 0.868 | 0.916 | 1.804 | 1.00× |
| 1,000,000 | 2 luồng | 0.868 | 0.481 | 1.341 | 1.90× |
| 1,000,000 | 4 luồng | 0.868 | 0.255 | 1.117 | 3.60× |
| 1,000,000 | 8 luồng | 0.868 | 0.288 | 1.153 | 3.18× |
| 10,000,000 | Tuần tự | 8.180 | 8.675 | 16.869 | 1.00× |
| 10,000,000 | 2 luồng | 8.180 | 4.578 | 12.775 | 1.89× |
| 10,000,000 | 4 luồng | 8.180 | 2.532 | 10.738 | 3.43× |
| 10,000,000 | 8 luồng | 8.180 | 2.760 | 11.166 | 3.14× |

Cấu hình 4 luồng có thời gian tính thấp nhất trong ba kích thước đã thử. Với 10 triệu phần tử, phần tính giảm từ 8,675 ms xuống 2,532 ms, tương ứng 3,43×. Khi tính cả khởi tạo, trung vị giảm từ 16,869 ms xuống 10,738 ms, tương ứng 1,57×.

[Dữ liệu 288 lần đo](dot_product_m2.csv) ghi thời gian bằng giây. Các cột `threads` và `actual_threads` lần lượt là số luồng yêu cầu và số luồng kiểm tra được.

## Kiểm tra lại số liệu từ CSV

File `dot_product_m2.csv` lưu 288 mẫu của đợt đo ngày 04/12/2026. Mỗi dòng có số lượt `rep`, chế độ `mode`, số luồng yêu cầu và số luồng đã kiểm tra. Chương trình dòng lệnh hiện tại ghi một mẫu mỗi lần chạy vào `sample.csv` với bộ cột riêng. [Lệnh chạy A1](../../README.md#a1--tích-vô-hướng-tuần-tự-và-openmp)

Từ thư mục gốc của repo, chạy đoạn sau bằng Python 3 để tính lại các cột trong bảng. Đoạn lệnh lấy trung vị trực tiếp từ `total_s` để giữ đúng tổng của từng lần đo.

```bash
python3 - <<'PYTHON'
import csv
from collections import defaultdict
from statistics import median

groups = defaultdict(list)
with open("vector/benchmark_results/dot_product_m2.csv", newline="") as source:
    for row in csv.DictReader(source):
        key = (int(row["n"]), row["mode"], int(row["threads"]))
        groups[key].append(row)

print("N mode threads samples init_ms compute_ms total_ms speedup")
for (n, mode, threads), rows in sorted(groups.items(), key=lambda item: (item[0][0], item[0][2])):
    baseline = median(float(row["compute_s"]) for row in groups[n, "seq", 1])
    times = [median(float(row[col]) for row in rows) for col in ("init_s", "compute_s", "total_s")]
    print(n, mode, threads, len(rows), *(f"{t * 1000:.3f}" for t in times), f"{baseline / times[1]:.2f}x")
PYTHON
```

## Ghi chú review tại phiên bản b98e4c5

Các nhận xét dưới đây ghi lại trạng thái mã nguồn khi nhóm thực hiện đợt đo. Phiên bản hiện tại đã nhận kích thước và số luồng qua dòng lệnh, kiểm tra lỗi ghi CSV và bổ sung lệnh biên dịch có OpenMP.

- Benchmark gốc cố định số phần tử ở 10 triệu, cố định cấu hình tuần tự và chỉ ghi một mẫu mỗi lần chạy. Nên nhận kích thước, số luồng và số lần lặp từ tham số dòng lệnh. [Khởi tạo và chọn cấu hình](https://github.com/tung-duong1005/mi4364-ttss/blob/b98e4c54e90f2f77136cb11dfeb46cd1d77fdba6/vector/dot_product_benchmark.c#L20-L43)
- `total_time` tính khởi tạo và tính toán. Lượt chạy làm nóng, giải phóng bộ nhớ và ghi CSV nằm ngoài phép cộng này. [Phạm vi bấm giờ](https://github.com/tung-duong1005/mi4364-ttss/blob/b98e4c54e90f2f77136cb11dfeb46cd1d77fdba6/vector/dot_product_benchmark.c#L40-L76)
- Lỗi mở CSV vẫn trả mã thoát `0`. Nên kiểm tra thêm trạng thái ghi và đóng file để script thí nghiệm nhận ra lần chạy lỗi. [Ghi CSV và mã thoát](https://github.com/tung-duong1005/mi4364-ttss/blob/b98e4c54e90f2f77136cb11dfeb46cd1d77fdba6/vector/dot_product_benchmark.c#L43-L49)
- Lệnh trong README gốc đang biên dịch riêng `dot_product.c` nên thiếu `main()`. Benchmark dùng `dot_product_benchmark.c` làm điểm vào và cần bật OpenMP. [Lệnh biên dịch được review](https://github.com/tung-duong1005/mi4364-ttss/blob/b98e4c54e90f2f77136cb11dfeb46cd1d77fdba6/README.md#L33-L38)
