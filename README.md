# Kisho (起床)

Open source BL2 reimplementation for Exynos990 (Exynos9830/S5E9830).

## Overview

This is an open source BL2 implementation for Exynos990 devices, for people who want to mess around with DRAM parameters or just want an OSS replacement.

## Disclaimer

This software is provided **"as is"** without any warranty of any kind, express or implied. By using this, you acknowledge that:

* Modifying the bootloader or flashing modified images carries **a high risk of permanently damaging your device** (bricking).
* You are solely responsible for any consequences resulting from the use, misuse, or inability to use this software.
* The maintainers and contributors of this project are **not liable for any damage**, data loss, device malfunction, or legal issues that may arise.

Proceed only if you fully understand the risks and implications.

## How to build

```
make -j$(nproc --all)
```

## How to use

- Sign yourself and flash (untested)
- Combine with [secure boot off payload](https://github.com/halal-beef/exynos990-payloads/tree/secureboot-off-boot) and USB boot.

## TODO

- [ ] Clean up remaining code, mostly done, mostly formatting stuff left.
- [ ] Figure out remaining unknowns (?)

## Credits

- [henr1kas](https://github.com/henr1kas) For DMC research and giving me the inspiration to undertake this.
- [shomykohai](https://github.com/shomykohai) MMIO stuff.
