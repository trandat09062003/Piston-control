# Piston-control

Firmware STM8S003K3 cho mạch điều khiển xi lanh điện 24VDC có biến trở phản hồi vị trí (hành trình 400mm, 7 điểm nhớ EEPROM).

---

## Tiếng Việt

### 1. Phần cứng sử dụng
- **Vi điều khiển:** STM8S003K3 (LQFP32, 16MHz HSI)
- **Xi lanh điện:** Vmotion LA03P (24VDC, hành trình 400mm, tải 200N, tốc độ 40mm/s, phản hồi biến trở 10kΩ)
- **Hiển thị:** LCD 16x2 (chế độ 4-bit trên Port C)
- **Đầu ra:** 2 relay đảo chiều động cơ (`PF4`, `PB7`), còi báo (`PA3`), đèn nền LCD (`PB6`)
- **Đầu vào:** 7 nút nhấn / công tắc ngoài kéo xuống GND (`VT1`–`VT7`) và tín hiệu biến trở `VR` (`PB3 / AIN3`)

### 2. Sơ đồ đấu dây

**Domino dưới (trái sang phải):**

| Chân mạch | Chức năng | Đấu nối |
|---|---|---|
| `24V-` | Nguồn âm | Cực âm nguồn 24VDC |
| `24V+` | Nguồn dương | Cực dương nguồn 24VDC (3A–5A) |
| `GND` | Mass biến trở | Dây xanh lá |
| `VR` | Tín hiệu biến trở | Dây trắng |
| `5V` | Nguồn 5V biến trở | Dây đỏ |
| `Motor+` | Động cơ + | Dây nâu |
| `Motor-` | Động cơ - | Dây xanh dương |

**Domino trên:** `GND` và `Vt1`–`Vt7` đấu song song với 7 nút trên mặt hộp để kích bằng nút nhấn/công tắc ngoài.

### 3. Hiệu chỉnh & tính năng firmware
- Quy đổi ADC 10-bit (`8..474`) sang hành trình thực tế **`000mm` – `400mm`** và **`0%` – `100%`**.
- Cập nhật giá trị vị trí liên tục trong cả chế độ cài đặt và vận hành.
- Lưu 7 điểm nhớ (`VT1`–`VT7`) trực tiếp bằng giá trị ADC vào EEPROM nội (`0x4000`), sai số dừng `±5` ADC.
- Tự nhận biết khi motor chạy ngược hướng hoặc kẹt hành trình (sau 1.5s tự đảo chiều thử lại, kẹt cả 2 chiều sẽ ngắt relay và báo `Loi: Ket motor!`).

### 4. Hướng dẫn sử dụng
1. **Vào cài đặt:** Nhấn giữ đồng thời `VT1` + `VT2` khoảng 1.5 giây đến khi hiện `CHE DO CAI DAT`.
2. **Chọn ô nhớ:** Nhấn `VT5` (tăng) hoặc `VT6` (giảm) để chọn `VT1`–`VT7`.
3. **Di chuyển tay:** Nhấn giữ `VT3` hoặc `VT4` để chạy piston tới vị trí cần đặt.
4. **Lưu vị trí:** Nhấn `VT1` (`Da luu VT...`).
5. **Thoát ra vận hành:** Nhấn giữ `VT2` khoảng 1 giây (`THOAT CAI DAT`).
6. **Chạy tự động:** Bấm nút `VT1`–`VT7`, piston tự chạy tới vị trí đã lưu và dừng.

### 5. Biên dịch và nạp code
Yêu cầu: **SDCC** (biên dịch STM8) và **ST Visual Programmer (`STVP_CmdLine`)** qua **ST-Link V2 (SWIM)**.

```bat
build.bat
flash.bat
```

---

## English

### 1. Hardware Overview
- **MCU:** STM8S003K3 (LQFP32, 16MHz HSI)
- **Actuator:** Vmotion LA03P linear actuator (24VDC, 400mm stroke, 200N, 40mm/s, 10kΩ potentiometer feedback)
- **Display:** 16x2 character LCD (4-bit mode on Port C)
- **Outputs:** Dual-relay H-bridge (`PF4`, `PB7`), buzzer (`PA3`), LCD backlight (`PB6`)
- **Inputs:** 7 active-low position buttons (`VT1`–`VT7`) and analog feedback `VR` (`PB3 / AIN3`)

### 2. Wiring

**Bottom terminal block (left to right):**

| Pin | Description | Wire |
|---|---|---|
| `24V-` | Power ground | 24VDC (-) |
| `24V+` | Power supply | 24VDC (+) (3A–5A recommended) |
| `GND` | Potentiometer (-) | Green |
| `VR` | Potentiometer wiper | White |
| `5V` | Potentiometer (+) | Red |
| `Motor+` | Actuator motor | Brown |
| `Motor-` | Actuator motor | Blue |

**Top terminal block:** `GND` and `Vt1`–`Vt7` are wired in parallel with the onboard buttons for external switch control.

### 3. Firmware Features
- Maps 10-bit ADC readings (`8..474`) to **`000mm` – `400mm`** and **`0%` – `100%`**.
- Live ADC/position readout during both Setup and Run modes.
- Stores 7 target positions (`VT1`–`VT7`) in internal EEPROM (`0x4000`) with `±5` ADC deadband.
- Built-in direction auto-correction and 1.5s stall protection (`Loi: Ket motor!` if both directions stall).

### 4. Operation
1. **Enter Setup:** Hold `VT1` + `VT2` together for 1.5s until `CHE DO CAI DAT` appears.
2. **Select slot:** Press `VT5` / `VT6` to cycle through `VT1`–`VT7`.
3. **Jog actuator:** Hold `VT3` or `VT4` to move the piston manually.
4. **Save position:** Press `VT1` (`Da luu VT...`).
5. **Exit Setup:** Hold `VT2` for 1s (`THOAT CAI DAT`).
6. **Run mode:** Press any saved `VT1`–`VT7` button to move automatically to that position.

### 5. Build and Flash
Requirements: **SDCC** (`sdcc -mstm8`) and **ST Visual Programmer (`STVP_CmdLine`)** with **ST-Link V2 (SWIM)**.

```bat
build.bat
flash.bat
```
