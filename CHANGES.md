# Fixes (untested on hardware - not built here)

1. **MMIO addresses were Linux virtual (0xF5xxxxxx), not bus addresses.** DeviceMemoryMap.h, PCDs (GpioBase, PcdTimerBase, PcdSdhci*), eMMC (MMCHS.h) and DMA now use the physical addresses (keypad 0x40250000, GPIO 0x40280000, eMMC 0x20600000, SD 0x20300000, USB 0x20200000, DMA 0x20100000).
2. **MMU map lacked the regions the drivers touch** (AP AHB 0x20D00000, AP CKG 0x71200000, AP APB 0x71300000, AON APB/PMU/CKG 0x402xxxxx...). Added as 1 MB device sections.
3. **Memory map overlaps**: DXE heap ran over SMEM and the modem carve-out; now ends at 0x87800000 (PcdUefiMemPoolSize 0x06B00000). Added DTS /memreserve/ regions. PrePi HobConstructor got a size where a top address was expected.
4. **Timer IRQs 18/19 were copied from the Qualcomm port**; Cortex-A7 uses PPI 29/30/27/26. KeypadDxe polls from a timer event, so this alone killed the buttons. Removed the duplicate PcdArmArchTimerFreqInHz declaration in the DEC. TimerLib now detects a stopped system counter and falls back to the PMU cycle counter; SC8830PkgDxe prints which one is used.
5. **Keypad**: volume keys are on the matrix keypad controller, not GPIO 114/115. Vol+ had no scan code. Mapping: Vol+ Up, Vol- Down, Home = Enter.
6. **eMMC**: clock-gate/reset bits are in AP AHB (0x20D00000), not AP APB.
7. **GPIO driver** read the pinctrl block; now real GPIO groups.

Not done: USB host/OTG (no controller driver exists in the tree).
