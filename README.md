# ZeroC8 homepage

The start page of https://runwayperformance.com/, written in C++, compiled to WebAssembly and drawn with WebGPU.

| Path | Contents |
|---|---|
| `src/main.cpp` | Start-up, controller, keyboard and mouse, and the picture of each frame |
| `src/gpu.cpp` | WebGPU: one shader and one instanced draw call for everything |
| `src/logo.cpp`, `src/news.cpp` | The burning logo and the news scroller |
| `src/text.cpp` | Text and line breaks, with stb_truetype |
| `src/page.cpp` | All calls into the browser's document |
| `web/` | The HTML page, imprint, pictures, fonts, and `home.js`, which every game loads from this site |

`web/index.html` holds the texts, links and layout. With WebGPU it lies invisibly over the canvas, so links, keyboard focus and screen readers work as usual. Without WebGPU it is the visible page, and the C++ code draws only the logo and the scroller into it. Add `?html` to the address to see that version.

**Change the news:** edit the `<p id="news">` line in `web/index.html`. The scroller has letters, digits, Ä Ö Ü and `. , ! ? : ' - +`.

**Build and try** (needs Emscripten 3.1.69 or a similar 3.1 version, and CMake):

    emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release && cmake --build build-web
    python3 -m http.server -d build-web/site 8000

**Deploy:** `deploy/deploy.sh` builds the committed version, publishes it and checks the live files. The previous version stays on the server in `/var/www/landing.prev`.
