# Third-party notices

g64coopdx's own code is under the MIT license ([LICENSE](LICENSE)).

The lobby server uses only Go's standard library.

## weemitt

`weemitt/` is a copy of [weemitt](https://github.com/Eddie-Lack/weemitt), the native PC port of Glover, added with
`git subtree`. That repository is archived, and the copy is now the only weemitt. `weemitt/SOURCE` names the weemitt
commit it was last taken from. It is under weemitt's MIT license
([weemitt/LICENSE](weemitt/LICENSE)), and its own [THIRD_PARTY_NOTICES.md](weemitt/THIRD_PARTY_NOTICES.md) lists the
code that weemitt holds from other projects (Dear ImGui, and the game logic from gloveworld). g64coopdx's changes to
the copy are under the same license.

When a library or another project's code is added, list it here with its source, its version and its full license
text. The libraries planned so far are named in
[docs/discovery/repository.md](docs/discovery/repository.md#license).

## Monocypher

`third_party/monocypher/` holds [Monocypher](https://monocypher.org) 4.0.2, unchanged: `monocypher.c`,
`monocypher.h` and its `LICENCE.md`. It is the cryptography library that seals the session's messages
(src/session/seal.c). `third_party/monocypher/README.md` names the source and the archive's checksum. Monocypher is
dual-licensed, BSD 2-Clause or CC0; g64coopdx uses it under BSD 2-Clause:

```
Copyright (c) 2017-2023, Loup Vaillant
Copyright (c) 2017-2019, Michael Savage
Copyright (c) 2017-2023, Fabio Scotoni
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the
   distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Lua

`weemitt/third_party/lua/` holds [Lua](https://www.lua.org) 5.4.9: its core, its auxiliary library and four of its
libraries. It runs the scripts of level packs (weemitt/src/port/g64lua.c). The pack tool, g64pack, holds its core
and its auxiliary library too. It compiles a pack's script with them (tools/g64pack_lua.c). Two lines are changed, in `llimits.h` and
`luaconf.h`; `weemitt/third_party/lua/README.md` names the source, the archive's checksum and the changes. Lua is under the MIT
license:

```
Copyright (C) 1994-2025 Lua.org, PUC-Rio.

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## OpenXR

`third_party/openxr/` holds four of the Khronos OpenXR headers from the OpenXR SDK 1.1.65, unchanged. The VR mode's
OpenXR layer (src/client/vrxr.c) includes them. `third_party/openxr/README.md` names the source and the commit. They
are under the Apache License 2.0 or the MIT license; g64coopdx uses them under the Apache License 2.0. Its full text is
`third_party/openxr/LICENSE-Apache-2.0.txt`. Their notice:

```
Copyright (c) 2017-2026 The Khronos Group Inc.

SPDX-License-Identifier: Apache-2.0 OR MIT
```

The Windows release ships `openxr_loader.dll`, the Khronos OpenXR loader, built from the same SDK by
tools/build_openxr_loader.sh. It is under the Apache License 2.0 (`LICENSE-openxr-loader.txt` next to it). It holds
JsonCpp, which is in the public domain or under the MIT license (`LICENSE-jsoncpp.txt` next to it). The program loads
the loader at run time; on Linux it uses the system's loader.

## mbedTLS and zlib

The Archipelago client (src/archipelago, docs/archipelago.md) and the updater (src/update, docs/updates.md) link two
libraries. tools/build_ap_deps.sh fetches
each from its official repository at one tag, checks the tag's commit, and builds it as a static library into
`weemitt/deps/`. The repository holds neither.

- [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6.8 (commit 82e69999f911): TLS, certificates, SHA-1 and base64
  for the client's secure connections, and TLS and SHA-256 for the updater's downloads. It is dual-licensed, Apache License 2.0 or GPL-2.0-or-later; g64coopdx uses it
  under the Apache License 2.0. Its full text is `third_party/openxr/LICENSE-Apache-2.0.txt`. Its notice:

  ```
  Copyright The Mbed TLS Contributors
  SPDX-License-Identifier: Apache-2.0 OR GPL-2.0-or-later
  ```

- [zlib](https://github.com/madler/zlib) 1.3.2 (commit da607da739fa): the WebSocket's compression, the save's
  CRC-32, and the updater's zip and tar.gz archives. Its license:

  ```
  Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

  Jean-loup Gailly        Mark Adler
  ```

The Archipelago world (`archipelago/glover_pc`) is Python code for [Archipelago](https://github.com/ArchipelagoMW/Archipelago),
which is under the MIT license. The world imports Archipelago's modules when Archipelago loads it; the repository holds
none of Archipelago's code.

## libgarib

`src/client/fla2.c`, the bounded reader of compressed (FLA2) banks, is ported from Glovebox's
`crates/core/src/fla2.rs`. Glovebox ported that code from [libgarib](https://github.com/naclomi/libgarib) (by
naclomi), at commit `cf879296afc5108867de03facbca428923618f29`. libgarib is under the MIT license, copyright (c) 2021
Naomi Alterman. g64coopdx's changes to the port are under the same license. The text below is libgarib's
`LICENSE.md` at that commit:

```text
# Note

This repository contains descriptions of software interfaces and
implementations of algorithms that were reverse-engineered in a "clean room"
manner from copies of game software legally possessed by the repository author.
The re-interpretations of these original game softwares are available under the
MIT License, detailed below.

# MIT License

Copyright (c) 2021 Naomi Alterman 

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
