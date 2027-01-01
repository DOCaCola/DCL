# zlib provenance

Vendored version: 1.3.2 (zlib license). Retrieved 2026-10-13.

- [Release tarball](https://zlib.net/zlib-1.3.2.tar.gz)
- [Published SHA-256](https://zlib.net/)

Tarball SHA-256: `bb329a0a2cd0274d05519d61c667c062e06990d72e125ee2dfa8de64f0119d16`. Verified before extraction.

SHA-256 of unchanged release bytes:

```text
9cd1443a24ff2a3053961695bd432035c58347386a420d3388232376ebabe211  adler32.c
da37f3483e77c20f64c28cf55d62d7bed9d62af33eb401be906835d84539b9c9  crc32.c
9a2223575183ac2ee8a247f20bf3ac066e8bd0140369556bdbdffc777435749e  crc32.h
90221ea7d762e7044057f6ad5013e969086c6ba3d3051716b7aa786d7a6362ec  inflate.c
e6a43bd0e24ab2cf5fa1dca630859e9a2f6a721f033f75faf179f5c0299e4fe2  inflate.h
f7ee9ce5925fc9d1579c76e574feed85f5ca4ccddc446a7795578854bbc65743  inftrees.c
d3a7ea301d8ec514823d052a2e42af4636bc81a0cf07052f526030f208068fb8  inftrees.h
f96787a11bb7131ffd2221fb40db27f6a5a1dfb12f59c0bc388807010749c34a  inffast.c
05cc5dc9ff1da7b8b52a4bd8bda0d8a5c236a2f39efe84b941516ea13857e6c5  inffast.h
fd7c4b1dbdacb283421d0675744aaecda44e840e183b5131448bac94564f6adb  inffixed.h
1279908a15580224a2c1f377555ffdd150327fed71801aa77fc35978dcb741c8  zutil.c
a12243cc6d338ffad0c8e3500fbc05bc7fdcdc25a469393b1c2f7e5df307fff3  zutil.h
818667d6ab6a37fe7469cb06a7f0cb2c2cb2f2c948a03e5accf1a4a74bf3020a  zlib.h
cb7c2c84211473b4699223edd363d3207b43b9578e739b5bf638f42204ea6e0f  zconf.h
db7690315cda93c0742701365d5218932ff0e2e6b8713c95019553502ada7d2b  gzguts.h
e32ff4e00d9d94930537635291da39e7e612703334bf6fde8c7f1686fe8a45a2  LICENSE
```

Only the inflate dependency sources are compiled. Sources and notices are unmodified.
CMake verifies every listed source/header/license hash; nothing is downloaded at build time.
The dependency is private to Dcl::Windows and no public DCL header exposes zlib.
