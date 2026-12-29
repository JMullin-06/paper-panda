// Serves the web build (or a packaged dist/) under /game/, a subpath, so anything that assumes the site root fails.
// Usage: node serve.js [port]. PP_WEB_DIR picks the folder (default: build-web-release).
const fs = require('fs');
const http = require('http');
const path = require('path');

const root = path.resolve(process.env.PP_WEB_DIR || path.join(__dirname, '../../build-web-release'));
// dist/ starts at index.html, an unpackaged build at paperpanda.html.
const packaged = !fs.existsSync(path.join(root, 'paperpanda.html'))
  && fs.existsSync(path.join(root, 'index.html'));
const entry = packaged ? './' : 'paperpanda.html';
const types = {
  '.html': 'text/html; charset=utf-8',
  '.js': 'text/javascript',
  '.css': 'text/css',
  '.wasm': 'application/wasm',
};

function serve(port) {
  if (!packaged && !fs.existsSync(path.join(root, 'paperpanda.html'))) {
    throw new Error(`No web build in ${root}. See docs/TESTING.md.`);
  }
  const server = http.createServer((request, response) => {
    const url = request.url.split('?')[0];
    // normalize() on a rooted path drops any "..", so nothing outside the folder is served.
    const name = path.posix.normalize(url.replace(/^\/game/, '')).slice(1) || 'index.html';
    const file = path.join(root, name);
    if (!url.startsWith('/game/') || !fs.existsSync(file) || !fs.statSync(file).isFile()) {
      response.writeHead(404);
      response.end();
      return;
    }
    response.writeHead(200, {
      'Content-Type': types[path.extname(file)] || 'application/octet-stream',
      'Content-Length': fs.statSync(file).size,
    });
    fs.createReadStream(file).pipe(response);
  });
  return new Promise((resolve) => server.listen(port, '127.0.0.1', () => resolve(server)));
}

module.exports = { serve, root, entry };
if (require.main === module) serve(Number(process.argv[2]) || 8123);
