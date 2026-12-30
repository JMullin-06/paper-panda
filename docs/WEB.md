# Web version: build, serve, deploy

The result is a folder of static files. It needs no server code, special headers or HTTPS-only
browser features, but it has to be served over HTTP(S): opening `index.html` from disk does not work.

## 1. Set up the tools

You need Git, CMake 3.24+, Ninja, Python 3 and the Emscripten SDK. The project is built and tested
with Emscripten 4.0.9; other versions may work but have not been tried.

```bash
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk
./emsdk install 4.0.9
./emsdk activate 4.0.9
source ./emsdk_env.sh        # Windows: emsdk_env.bat. Repeat in each new terminal.
```

## 2. Build

From the game's folder:

```bash
emcmake cmake --preset web-release
cmake --build --preset web-release --target dist
```

The first build downloads and compiles the libraries. It produces:

```
dist/
  index.html
  build/<hash>/    paperpanda.js, .wasm, .data, shell.js, shell.css
  _headers         cache rules for Netlify and Cloudflare Pages
  vercel.json      the same rules for Vercel
```

`<hash>` is taken from the files' contents. A new build has new URLs, so a browser never mixes a
cached `.js` with a new `.wasm`. Every path is relative: the folder works at a site's root or in any
subfolder. Always upload the whole folder.

## 3. Serve it locally

```bash
python3 -m http.server 8000 -d dist
```

Open <http://localhost:8000/>.

## 4. Deploy

Pick one host. You need your own account. Build first, as above.

### GitHub Pages

The workflow `.github/workflows/pages.yml` builds and publishes for you.

1. Merge the workflow into the default branch: GitHub only offers manual runs for workflows there.
2. In the repository, open **Settings → Pages** and set **Source** to **GitHub Actions**.
3. Open **Actions → Deploy to GitHub Pages → Run workflow**.

The address is `https://<user>.github.io/<repository>/`. GitHub Pages ignores `_headers` and sets
its own short cache time, so for a few minutes after a new release a returning visitor may still get
the old `index.html`, whose files are gone. The page then says it could not download them; reloading
later fixes it. Pages has a 1 GB site limit and a soft limit of 100 GB of traffic a month.

### Cloudflare Pages

```bash
npx wrangler login
npx wrangler pages deploy dist --project-name=paper-panda
```

> Web builds open on a login screen, which needs the account API (docs/accounts/SETUP.md). For a
> host without it, such as GitHub Pages, Netlify or Vercel, add `-DPP_ACCOUNTS=OFF` when configuring.

### Netlify

```bash
npx netlify-cli login
npx netlify-cli deploy --dir=dist --no-build --prod
```

Without `--prod` you get a preview address first.

### Vercel

```bash
npx vercel login
npx vercel deploy dist --prod
```

If it asks for a framework or a build command, choose "Other" and no build command.

Hosts change their tools; if a command is refused, check the host's own documentation.

## 5. Check the deployed site

Open it, press **Play**, change a setting, reload, and check that the setting is still there. Then
run the browser tests against it (Node.js 20+):

```bash
cd tests/web
npm ci
npx playwright install chromium
PP_URL=https://your-address/ npx playwright test --project=chromium
```

They run in a fresh browser profile, so they never touch your own save.

To check the headers (`<hash>` is the folder name in `dist/build/`):

```bash
curl -sI -H 'Accept-Encoding: br, gzip' https://your-address/build/<hash>/paperpanda.wasm
```

- `content-type` should be `application/wasm`. With another type the game still loads, but slower,
  and the browser console says so.
- `content-encoding` should be `br` or `gzip`. The download is about 4.1 MB uncompressed and under
  2 MB compressed. Check `paperpanda.data` too: it is served as `application/octet-stream`, which
  some hosts do not compress.
- `cache-control` should include `immutable`, except on GitHub Pages.

## Saves

Progress is stored in the browser (IndexedDB), tied to the site's **origin**: the scheme, host name
and port.

- A new release at the same address keeps saves.
- Moving to another domain, including from `*.github.io` to your own, starts everyone afresh. Old
  saves cannot be moved over, so choose the address before you share it.
- Preview deployments usually have their own addresses, and so their own saves.
- All sites on one origin share storage. Every project page under `<user>.github.io` is one origin,
  and another Emscripten SDL game there would use the same database, in its own files.
- Clearing site data, or using a private window, loses progress.
