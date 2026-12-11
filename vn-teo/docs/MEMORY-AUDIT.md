# Memory audit

Exact 1.1.9 ELF static sections in bytes: IRAM vectors 0x404, IRAM text 0x19403, DRAM data 0x8d24, DRAM bss 0x7ac0, Flash text 0x21b004 and Flash rodata 0x144dd0. Dummy mapped ranges, including ext_ram.dummy, are not runtime heap allocations.

Measured 1.1.9 internal free bytes from the device: motor init 221079, AI idle 72695, listening 71927, media request 69403, successive HTTPS measurements 60719 / 44059 / 43243. Largest block 29696 to 13824. PSRAM reported free 8264244. The configured LVGL cache limit is not an occupancy measurement.

1.2.0 component/file linker size reports are size-components.txt and size-files.txt. BUILD-REPORT.json compares APP BIN with exact 1.1.9. These are build-time data. Runtime before/after 1.2.0 heap, allocation failure frequency and leak measurements require a robot.

Known configured TEO task stacks: serial 4096, hardware 4096, media control 8192 bytes. Native AFE communication fetch task 3072 bytes. Use TEO_TASK_STATUS for priorities, states and measured minimum remaining stacks. TEO_RAM_STATUS reports heap capabilities and low watermark. Per-module dynamic attribution is not available from a global heap snapshot. DMA and 64 KiB reservation remain unchanged.

## Lightweight delta

BUILD-REPORT compares the exact previous 1.2.0 APP with this build. See size-files.txt and size-components.txt for the new link. Radio player, HLS implementation, disabled SD decoder source and the now-unused esp_audio_codec dependency were removed from build inputs. Heap savings on hardware and navigation phase timing are pending runtime measurement.
