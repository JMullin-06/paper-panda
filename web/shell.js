// The page around the game: loading, the Play button, fullscreen and errors. Loaded before the
// game's script, because it creates the Module object that script reads.
var Module = (function () {
  // The folder this script was loaded from. The .wasm and .data files are next to it, which in a
  // packaged site (cmake/PackageWeb.cmake) is not the folder the page is in.
  var assetFolder = new URL('.', document.currentScript.src).href;

  function byId(id) { return document.getElementById(id); }

  var canvas = byId('canvas');
  var stage = byId('stage');
  var fullscreenButton = byId('fullscreen');
  var playButton = byId('play');
  var progress = byId('progress');
  var statusText = byId('status');

  var holding = false; // main() is waiting for the Play button
  var started = false;
  var failed = false;
  var noticeTimer = null;
  var remaining = 0; // things main() is still waiting for

  // --- errors ---------------------------------------------------------------

  function fatal(detail, message) {
    if (failed) return; // the first error is the useful one
    failed = true;
    if (document.fullscreenElement) setFullscreen(false);
    byId('loading').hidden = true;
    byId('error-message').textContent = message ||
      (started ? 'The game stopped working.' : 'The game could not be loaded.');
    byId('error-detail').textContent = detail || '';
    byId('error').hidden = false;
  }

  // Capture phase: a script or stylesheet that fails to download does not bubble.
  window.addEventListener('error', function (event) {
    var target = event.target;
    if (target && target !== window) {
      if (target.tagName === 'SCRIPT') fatal('Could not download ' + target.getAttribute('src'));
      return;
    }
    // Once the game runs, only a crash inside WebAssembly is known to be fatal.
    var crash = window.WebAssembly && event.error instanceof WebAssembly.RuntimeError;
    if (!started || crash) fatal(event.message);
  }, true);

  window.addEventListener('unhandledrejection', function (event) {
    if (!started) fatal(String(event.reason));
  });

  canvas.addEventListener('webglcontextlost', function () {
    fatal('The browser lost the graphics context.');
  });

  byId('reload').addEventListener('click', function () { location.reload(); });

  // --- fullscreen -----------------------------------------------------------

  var request = stage.requestFullscreen || stage.webkitRequestFullscreen;
  var exit = document.exitFullscreen || document.webkitExitFullscreen;

  function isFullscreen() {
    return (document.fullscreenElement || document.webkitFullscreenElement) === stage;
  }

  function notice(text) {
    var box = byId('notice');
    box.textContent = text;
    box.hidden = false;
    clearTimeout(noticeTimer);
    noticeTimer = setTimeout(function () { box.hidden = true; }, 4000);
  }

  function refused() {
    notice('The browser refused. Use the Fullscreen button.');
  }

  function setFullscreen(on) {
    if (on === isFullscreen() || !request) return;
    try {
      var result = on ? request.call(stage) : exit.call(document);
      if (result && result.catch) result.catch(refused);
    } catch (error) {
      refused();
    }
  }

  // SDL only measures the canvas again when the window says it was resized.
  function remeasure() {
    window.dispatchEvent(new Event('resize'));
  }

  function focusGame() {
    var typing = document.activeElement && document.activeElement.closest('#account');
    if (started && !failed && !typing) canvas.focus({ preventScroll: true });
  }

  function onFullscreenChange() {
    var on = isFullscreen();
    fullscreenButton.textContent = on ? 'Exit fullscreen' : 'Fullscreen';
    var keyboard = navigator.keyboard;
    if (on) {
      // Where it exists (Chrome, Edge), Keyboard Lock hands Escape to the game.
      var escapeAdvice = function () { notice('Esc leaves fullscreen. Press P to pause.'); };
      if (keyboard && keyboard.lock) {
        keyboard.lock(['Escape']).then(function () {
          notice('Hold Esc to leave fullscreen.');
        }, escapeAdvice);
      } else {
        escapeAdvice();
      }
    } else {
      if (keyboard && keyboard.unlock) keyboard.unlock();
      byId('notice').hidden = true;
    }
    remeasure();
    focusGame();
  }

  if (request && (document.fullscreenEnabled || document.webkitFullscreenEnabled)) {
    fullscreenButton.hidden = false;
  }
  fullscreenButton.addEventListener('click', function () {
    fullscreenButton.blur(); // or Space and Enter would press it again
    setFullscreen(!isFullscreen());
    focusGame();
  });
  // With the keyboard limited to the canvas (login builds), a click must give it focus.
  canvas.addEventListener('pointerdown', function () {
    if (!document.getElementById('account')) focusGame();
  });

  // SDL must not hear of this. Once it believes its window is fullscreen it stops resizing the
  // canvas, and the picture stretches when the screen changes shape. To SDL, going fullscreen is
  // just the canvas changing size. Capturing on the window runs before SDL's own listener.
  ['fullscreenchange', 'webkitfullscreenchange'].forEach(function (type) {
    window.addEventListener(type, function (event) {
      event.stopImmediatePropagation();
      onFullscreenChange();
    }, true);
  });

  byId('controls').addEventListener('toggle', focusGame);

  // Opening the controls list resizes the game without resizing the window.
  if (window.ResizeObserver) new ResizeObserver(remeasure).observe(stage);

  // --- loading --------------------------------------------------------------

  // Offered only once nothing but the button is left to wait for.
  function offerPlay() {
    if (failed || started) return;
    progress.hidden = true;
    statusText.textContent = 'Ready';
    playButton.hidden = false;
    playButton.focus();
  }

  playButton.addEventListener('click', function () {
    started = true;
    byId('loading').hidden = true;
    canvas.focus({ preventScroll: true });
    // Loading is over. While setStatus exists, Emscripten starts main() from a timer; without
    // it, main() runs inside this click, so the browser lets the game start its audio.
    delete Module.setStatus;
    removeRunDependency('pp-play');
  });

  if (location.protocol === 'file:') {
    fatal('Serve the folder over HTTP, for example: python3 -m http.server',
          'The game cannot run from a file on disk.');
  } else if (!window.WebAssembly || !WebAssembly.Tag) { // Tag: WebAssembly exceptions
    fatal('Update to a current version of Chrome, Edge, Firefox or Safari.',
          'This browser is too old to run the game.');
  } else if (!document.createElement('canvas').getContext('webgl')) {
    // Tried on a spare canvas: the game's own must be left for SDL to set up.
    fatal('Turn on hardware acceleration, or try another browser.',
          'The game needs WebGL, which is not available.');
  }

  return {
    locateFile: function (path) { return assetFolder + path; },
    canvas: canvas,

    preRun: [function () {
      holding = true;
      addRunDependency('pp-play');
    }],

    monitorRunDependencies: function (left) {
      remaining = left;
      if (!holding || left !== 1) return;
      // Others may still be added in this same turn.
      setTimeout(function () {
        if (remaining === 1) offerPlay();
      }, 0);
    },

    setStatus: function (text) {
      var match = /\((\d+(?:\.\d+)?)\/(\d+)\)/.exec(text || '');
      if (match && Number(match[2]) > 0) {
        progress.max = Number(match[2]);
        progress.value = Number(match[1]);
        statusText.textContent = 'Loading… ' + Math.floor(100 * progress.value / progress.max) + '%';
      }
    },

    onAbort: function (reason) { fatal(String(reason)); },

    ppShell: {
      fatal: fatal,
      isFullscreen: isFullscreen,
      setFullscreen: setFullscreen
    }
  };
})();

// A right click is for the game. (Here, not in the page: its security policy allows no inline script.)
document.getElementById('canvas').addEventListener('contextmenu', (event) => event.preventDefault());
