# Paper Panda

A 2D platform adventure in C++20 (SDL3 and Box2D). It builds as a desktop game and, through
Emscripten, as a static web page for desktop browsers with a keyboard and mouse or trackpad.

## Play in a browser

Go here: https://07d8d988.paper-panda.pages.dev

OR

With the [Emscripten SDK](docs/WEB.md#1-set-up-the-tools) active:

```bash
emcmake cmake --preset web-release
cmake --build --preset web-release --target dist
python3 -m http.server 8000 -d dist      # then open http://localhost:8000/
```

To put it online, see [docs/WEB.md](docs/WEB.md).

## Desktop build

Needs CMake 3.24+, Ninja and a C++20 compiler. CMake downloads SDL3, Box2D and the other
libraries. On Linux, install the development packages listed in
[.github/workflows/ci.yml](.github/workflows/ci.yml) first.

```bash
cmake --preset native-release
cmake --build --preset native-release
ctest --preset native-release
```

## More

- [docs/WEB.md](docs/WEB.md): building, serving and deploying the web version
- [docs/TESTING.md](docs/TESTING.md): tests, and what to check by hand
- [docs/WEB_PORT_AUDIT.md](docs/WEB_PORT_AUDIT.md): how the web port was done and what is left
