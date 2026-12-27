# KawaiRun2PS3 (`v0.9.0`)

Native PlayStation 3 (PSL1GHT + SDL2) port of **Kawairun 2**.

## Exact Source Constants
- **Server sync (`GameRoomExtension.java`):** `50 ms` (20 Hz), `elapsedTicks=2.25f`, `startupSpeedTarget=8.0f`, ramp `+0.2f/tick`, `1500 px` BG segments, max speed `30.0f`, `randoms[100]`
- **Client physics (`FlxKeyboard-r2`):** stage `750x400`, `gravity=1.15`, `slideTime=1200ms`, `floatTime=1200ms`, `rollPermissionTime=500ms`
- **Controllers (`ControllerConfig.cs`):** exact P1 (Arrows) & P2 (WASD) defaults, deadzones (`7849/32767`, `8689/32767`), Swap X/O, live remapper (`L1`/`R1` switches P1/P2), `controller.cfg` persistence
- **Online server:** `kawairun2.puzzlebest.tech:9933` (SmartFoxServer 2X binary TCP, zone `KawaiZone`, `CVer=2.0.1`)

## PS3 HDD Paths (`/dev_hdd0/game/KR2P00001/USRDIR/`)
- `kawairun2.log` — startup & online diagnostics
- `save.cfg` (+ `save.cfg.bak`) — atomic progress save with FNV-1a checksum recovery
- `controller.cfg` — P1/P2 DualShock 3 remapper config
- `cloud_save.bin` — binary blob received from `SaveRecieve`
- `music/` — optional official HD WAV tracks (`tools/fetch_kr2_assets.sh`)

## Build (CI)
Built automatically via `.github/workflows/build-kr2-ps3.yml` using `hldtux/ps3dev:latest` with host C99 unit tests (`-Wall -Wextra -Werror`).
