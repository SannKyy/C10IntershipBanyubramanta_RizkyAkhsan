# controller

Package ROS 2 (Jazzy) untuk mengendalikan AUV/ROV dengan joystick (Xbox atau PS4).
Node `joy_controller` membaca `/joy` dan mengirim perintah gerak `x`, `y`, `depth`, dan `yaw`
ke `/cmd_vel`, ditambah beberapa perintah opsional.

```
Joystick -> joy_node -> /joy -> joy_controller -> /cmd_vel (geometry_msgs/Twist)
                                               -> /arm, /control_mode
```

## Fitur

| Perintah | Topic / field | Input (layout SDL) |
|---|---|---|
| x (maju/mundur) | `/cmd_vel` `linear.x` | Stick kiri vertikal |
| y (geser) | `/cmd_vel` `linear.y` | Stick kiri horizontal |
| depth (naik/turun) | `/cmd_vel` `linear.z` | Stick kanan vertikal |
| yaw (putar) | `/cmd_vel` `angular.z` | Stick kanan horizontal |
| pitch (opsional) | `/cmd_vel` `angular.y` | D-pad atas/bawah |
| roll (opsional) | `/cmd_vel` `angular.x` | D-pad kiri/kanan |
| ARM | `/arm` (`std_msgs/Bool`) | Start (PS4: Options) |
| DISARM | `/arm` | Back (PS4: Share) |
| Mode kendali | `/control_mode` (`std_msgs/String`) | Y (PS4: Triangle) |

Fitur keselamatan:
- **Arming**: sebelum ARM, `/cmd_vel` selalu nol.
- **Deadzone**: nilai stick di bawah 0,1 dianggap nol agar tidak drift.
- **Watchdog**: jika `/joy` berhenti lebih dari 0,5 detik, kendaraan otomatis DISARM dan perintah jadi nol.
- Indeks di luar jangkauan pada pesan `/joy` dianggap 0, jadi node tidak crash.

Mode kendali yang dikirim: `MANUAL`, `STABILIZE`, `DEPTH_HOLD` (berganti tiap tombol Y ditekan).
Efek tiap mode ditentukan oleh kontroler di sisi kendaraan. Node ini hanya mengirim namanya.

## Struktur

```
controller/
├── CMakeLists.txt
├── package.xml
├── config/
│   ├── sdl.yaml      # layout default Jazzy (Xbox/PS4 kabel USB)
│   └── xpad.yaml     # layout lama (D-pad sebagai axes)
├── launch/
│   └── controller.launch.py
└── src/
    └── controller_node.cpp
```

## Prasyarat

- Ubuntu 24.04 dengan ROS 2 Jazzy
- Package `joy` dan `colcon`

```bash
sudo apt update
sudo apt install ros-jazzy-joy python3-colcon-common-extensions
```

## Instalasi

```bash
mkdir -p ~/auv_ws/src
cd ~/auv_ws/src
git clone https://github.com/SannKyy/C10IntershipBanyubramanta_RizkyAkhsan.git
# package berada di subfolder controller/, colcon menemukannya otomatis

cd ~/auv_ws
source /opt/ros/jazzy/setup.bash
colcon build --packages-select controller
source install/setup.bash
```

Build berhasil jika muncul `Summary: 1 package finished`.
Setiap membuka terminal baru, jalankan `source ~/auv_ws/install/setup.bash`.

## Menjalankan

Colok joystick, lalu:

```bash
ros2 launch controller controller.launch.py
```

Jika D-pad terbaca sebagai axes (layout lama), pakai:

```bash
ros2 launch controller controller.launch.py layout:=xpad
```

Log yang diharapkan: `Siap (DISARMED). Tekan Start untuk ARM.`

## Verifikasi `/cmd_vel`

Di terminal lain:

```bash
source /opt/ros/jazzy/setup.bash
source ~/auv_ws/install/setup.bash
ros2 topic echo /cmd_vel
```

1. Gerakkan stick sebelum ARM: semua nilai nol.
2. Tekan **Start** (PS4: Options): log `ARMED`.
3. Gerakkan stick: `linear.x`, `linear.y`, `linear.z`, `angular.z` berubah.
4. Tekan **Back** (PS4: Share): kembali nol.

Topic lain: `ros2 topic echo /arm` dan `ros2 topic echo /control_mode`.

## Tes tanpa joystick

Jalankan node saja (tanpa `joy_node`):

```bash
ros2 run controller controller_node --ros-args \
  --params-file ~/auv_ws/install/controller/share/controller/config/sdl.yaml
```

Kirim data joystick palsu secara terus-menerus (ARM sambil menggerakkan stick):

```bash
ros2 topic pub -r 10 /joy sensor_msgs/msg/Joy \
"{axes: [0.0, 1.0, -1.0, 0.5, 0.0, 0.0], buttons: [0,0,0,0,0,0,1,0,0,0,0,0,0,0,0]}"
```

Hasil di `/cmd_vel`: `linear.x: 1.0`, `linear.y: 0.0`, `linear.z: 0.5`, `angular.z: -1.0`.
Gunakan `-r 10`, bukan `--once`, karena watchdog akan DISARM jika `/joy` berhenti.

## Mapping joystick

Layout SDL (default `config/sdl.yaml`):

| Input | Indeks |
|---|---|
| Stick kiri X / Y | axes 0 / 1 |
| Stick kanan X / Y | axes 2 / 3 |
| A, B, X, Y (PS4: Cross, Circle, Square, Triangle) | buttons 0, 1, 2, 3 |
| Back, Start (PS4: Share, Options) | buttons 4, 6 |
| D-pad atas, bawah, kiri, kanan | buttons 11, 12, 13, 14 |

Mapping bisa berbeda antar driver dan cara koneksi. Untuk memeriksanya:

```bash
ros2 run joy joy_node --ros-args -p autorepeat_rate:=0.0
ros2 topic echo /joy --field axes --flow-style
```

Gerakkan satu stick, lalu lihat indeks yang berubah. Jika berbeda, ubah nilai di file YAML
dan build ulang, atau override saat menjalankan:

```bash
ros2 run controller controller_node --ros-args -p axis_depth:=4 -p axis_yaw:=3
```

## Parameter

| Parameter | Default | Keterangan |
|---|---|---|
| `axis_x`, `axis_y` | 1, 0 | Stick kiri (maju/mundur, geser) |
| `axis_depth`, `axis_yaw` | 3, 2 | Stick kanan (naik/turun, putar) |
| `dpad_as_buttons` | true | false jika D-pad berupa axes |
| `axis_dpad_x`, `axis_dpad_y` | 6, 7 | Dipakai jika `dpad_as_buttons` false |
| `btn_dpad_up/down/left/right` | 11–14 | Dipakai jika `dpad_as_buttons` true |
| `btn_arm`, `btn_disarm`, `btn_mode` | 6, 4, 3 | Tombol ARM, DISARM, ganti mode |
| `deadzone` | 0.1 | Batas nilai stick yang diabaikan |
| `joy_timeout` | 0.5 | Detik tanpa `/joy` sebelum DISARM |

## Masalah umum

| Gejala | Solusi |
|---|---|
| `Package 'controller' not found` | `source ~/auv_ws/install/setup.bash` |
| `/cmd_vel` selalu nol | Belum ARM, atau `btn_arm` tidak cocok dengan joystick |
| Gerakan tertukar (depth muncul di yaw) | Coba `layout:=xpad`, atau periksa indeks dengan `ros2 topic echo /joy` |
| Tiba-tiba DISARM | `/joy` berhenti mengalir lebih dari 0,5 detik |
| Joystick tidak terdeteksi | `ls /dev/input/js*` dan `ros2 run joy joy_enumerate_devices` |
| Setelah edit YAML tidak berubah | Jalankan `colcon build --packages-select controller` lalu `source` lagi |

## Batasan

Node hanya menerbitkan perintah. Kendaraan bergerak jika ada node lain (driver thruster atau
simulator) yang membaca `/cmd_vel`.

## Lisensi

Apache-2.0 (sesuai `package.xml`).
