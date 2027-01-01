# nlohmann/json provenance

Vendored version: v3.12.0 (MIT). Retrieved 2026-10-08.
Annotated tag: 65ee68451d8eb2b5f3a30b410476ab83deb3289b.
Full commit: 55f93686c01528224f448c19128836e7df245f72.

- [Release header](https://github.com/nlohmann/json/releases/download/v3.12.0/json.hpp)
- [License at tag](https://raw.githubusercontent.com/nlohmann/json/v3.12.0/LICENSE.MIT)
- [Release and published digest](https://github.com/nlohmann/json/releases/tag/v3.12.0)
- [Annotated tag](https://api.github.com/repos/nlohmann/json/git/tags/65ee68451d8eb2b5f3a30b410476ab83deb3289b)

SHA-256 of unchanged downloaded bytes:

```text
aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63  json.hpp
46a65cffd1ea955132d95a8dd921640714a8d6b537d2e4e482d31145ae95b603  LICENSE.MIT
```

The header matches the release-published digest. Notices are preserved.
The private CMake include path uses these local files; no build-time download.

The upstream lexer owns a default string buffer (json.hpp:8648). MSVC debug STL
can allocate in noexcept string/vector constructors. Dependency allocation
failure is not promised to recover universally; DCL preparation fault tests do
not imply third-party allocation recovery. Upstream bytes remain unchanged.
