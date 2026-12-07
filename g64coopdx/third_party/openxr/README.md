# OpenXR headers

The Khronos OpenXR headers, unchanged, from the official OpenXR SDK (https://github.com/KhronosGroup/OpenXR-SDK), tag
`release-1.1.65`, commit `24a1f2b92d212501a2b1b8d30ffd53abf55fcfa8`:

- `include/openxr/openxr.h`
- `include/openxr/openxr_platform.h`
- `include/openxr/openxr_platform_defines.h`
- `include/openxr/openxr_reflection.h`

They are under the Apache License 2.0 or the MIT license (`SPDX-License-Identifier: Apache-2.0 OR MIT`). g64coopdx uses
them under the Apache License 2.0: `LICENSE-Apache-2.0.txt`. `LICENSE-MIT.txt` is the other choice, as the SDK has it.

The VR mode's OpenXR layer (src/client/vrxr.c) includes them. The program loads the OpenXR loader at run time; the
loader isn't here (docs/vr.md).
