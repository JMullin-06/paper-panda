// The browser half of AccountService, included when the game is built with PP_ACCOUNTS.
// The form is ordinary HTML over the canvas, so password managers, paste and screen readers
// work. What is typed stays here: the game only hears the username and the password's length.
(function () {
  var TIMEOUT_MS = 15000;
  var TAB_LOCK = 'paper-panda';
  // account::Form, in the same order.
  var FORMS = ['login', 'register', 'status', 'status', 'status'];
  var REGISTER = 1, OFFLINE = 3;

  var layer = null; // a 640x360 sheet laid over the game's picture
  var form = null;
  var live = null; // reads messages out
  var kind = -1; // account::Form
  var busy = false;
  var actions = [];
  var result = '';
  var ownsTab = false;
  var sessionTag = ''; // names this login in writes; useless for logging in
  var cloudResults = [];

  var LOADING_HINT = 'Keyboard and mouse or trackpad. Log in or create an account to play. ' +
    'Progress is still saved in this browser only.';
  var hint = document.querySelector('#loading .hint');
  if (hint) hint.textContent = LOADING_HINT;

  function element(tag, attributes, text) {
    var node = document.createElement(tag);
    for (var name in attributes) node.setAttribute(name, attributes[name]);
    if (text) node.textContent = text;
    return node;
  }

  function field(name, label, type, autocomplete) {
    var id = 'account-' + name;
    form.appendChild(element('label', { for: id, class: 'account-' + name }, label));
    form.appendChild(element('input', {
      id: id, name: name, type: type, autocomplete: autocomplete, class: 'account-' + name,
      autocapitalize: 'none', spellcheck: 'false', maxlength: type === 'password' ? '256' : '16'
    }));
  }

  function button(name, type, text) {
    var node = element('button', { type: type, class: 'account-' + name }, text);
    node.dataset.text = text;
    form.appendChild(node);
    return node;
  }

  function value(name) {
    var input = form && form.elements[name];
    return input ? input.value : '';
  }

  function push(type) {
    if (busy) return;
    var password = value('password');
    actions.push({
      type: type,
      username: value('username'),
      passwordLength: Array.from(password.normalize('NFC')).length,
      confirmMatches: password === value('confirm')
    });
  }

  function build(wanted) {
    if (!layer) {
      layer = element('div', { id: 'account' });
      live = element('p', { class: 'account-live', role: 'status', 'aria-live': 'polite' });
      document.getElementById('stage').appendChild(layer);
    }
    kind = wanted;
    busy = false;
    var typed = value('username');
    form = element('form', { novalidate: '', class: 'account-' + FORMS[wanted] });
    if (FORMS[wanted] !== 'status') {
      field('username', 'Username', 'text', 'username');
      field('password', 'Password', 'password', wanted === REGISTER ? 'new-password' : 'current-password');
    }
    if (wanted === REGISTER) {
      field('confirm', 'Confirm password', 'password', 'new-password');
      button('submit', 'submit', 'Create Account');
      button('switch', 'button', 'Back to log in').onclick = function () { push('login'); };
    } else if (FORMS[wanted] === 'login') {
      button('submit', 'submit', 'Login');
      button('switch', 'button', 'Create Account').onclick = function () { push('register'); };
    } else if (wanted === OFFLINE) {
      button('submit', 'submit', 'Try again');
    }
    form.addEventListener('submit', function (event) {
      event.preventDefault(); // the page must not reload or send the fields itself
      push('submit');
    });
    form.addEventListener('keydown', function (event) {
      if (event.key === 'Escape' && kind === REGISTER) push('login');
    });
    layer.replaceChildren(form, live);
    var first = form.elements['username'] || form.querySelector('button');
    if (form.elements['username']) form.elements['username'].value = typed;
    if (first) first.focus({ preventScroll: true });
  }

  function place(x, y, width) {
    var canvas = Module['canvas'];
    var scale = width * canvas.clientWidth / 640;
    layer.style.left = (canvas.offsetLeft + x * canvas.clientWidth) + 'px';
    layer.style.top = (canvas.offsetTop + y * canvas.clientHeight) + 'px';
    layer.style.transform = 'scale(' + scale + ')';
  }

  function setBusy(on) {
    if (on === busy) return;
    busy = on;
    Array.prototype.forEach.call(form.elements, function (node) {
      if (node.tagName === 'BUTTON') {
        node.disabled = on;
        node.textContent = on && node.type === 'submit' ? 'Please wait…' : node.dataset.text;
      } else {
        node.readOnly = on;
      }
    });
  }

  function outcome(status) {
    if (status === 200 || status === 201) return 'signedIn';
    if (status === 401) return 'badCredentials';
    if (status === 409) return 'usernameTaken';
    if (status === 429) return 'tooManyAttempts';
    if (status === 400 || status === 413) return 'invalid';
    if (status === 502 || status === 503 || status === 504) return 'unreachable';
    return 'failed';
  }

  function done(name, retryAfter, account) {
    result = JSON.stringify({ outcome: name, retryAfter: retryAfter || 0,
      username: (account && account.username) || '', accountId: (account && account.accountId) || '' });
    if (account) sessionTag = account.sessionTag || '';
    // After a refusal the password is typed again.
    if (name === 'badCredentials' && form && form.elements['password']) {
      var password = form.elements['password'];
      password.value = '';
      password.focus({ preventScroll: true });
    }
  }

  // One tab at a time: each keeps its own copy of the save files, so two would overwrite each
  // other's. Resolves false if another tab has the game; this one reloads once that tab closes,
  // to read the files it left behind.
  function claimTab() {
    if (ownsTab || !navigator.locks) return Promise.resolve(true);
    var forever = function () { return new Promise(function () {}); }; // held until the page goes
    return new Promise(function (resolve) {
      navigator.locks.request(TAB_LOCK, { ifAvailable: true }, function (lock) {
        if (lock) {
          ownsTab = true;
          resolve(true);
          return forever();
        }
        resolve(false);
        navigator.locks.request(TAB_LOCK, function () {
          location.reload();
          return forever();
        });
      }).catch(function () { resolve(true); }); // locks refused: play without the guard
    });
  }

  // Calls the API and reports what came of it. `accepted` is the statuses that carry the account.
  function call(url, options, accepted) {
    var controller = new AbortController();
    var timer = setTimeout(function () { controller.abort(); }, TIMEOUT_MS);
    options.credentials = 'same-origin';
    options.cache = 'no-store';
    options.signal = controller.signal;
    fetch(url, options).then(function (response) {
      if (accepted.indexOf(response.status) < 0) {
        var name = response.status === 401 && !options.method ? 'noSession' : outcome(response.status);
        done(name, Number(response.headers.get('Retry-After')));
        return;
      }
      // A host with no API can answer 200 with a web page.
      return response.json().then(function (body) {
        if (body && body.accountId) done('signedIn', 0, body);
        else done('failed');
      }, function () { done('failed'); });
    }, function () {
      done('unreachable');
    }).finally(function () { clearTimeout(timer); });
  }

  function cloudDone(request, outcome, revision, data) {
    cloudResults.push(JSON.stringify({ request: request, outcome: outcome, revision: revision || 0,
      data: data || '' }));
  }

  function cloudOutcome(status, body) {
    var code = body && body.error && body.error.code;
    if (status === 401 || code === 'session_changed') return 'signedOut';
    if (code === 'revision_conflict') return 'conflict';
    if (status === 400 || status === 413) return 'rejected';
    return status === 429 || status >= 502 ? 'unreachable' : 'failed';
  }

  // One call about the save. keepalive lets it outlive the page, so it has no time limit then.
  function cloud(request, options) {
    var controller = new AbortController();
    var timer = options.keepalive ? 0 : setTimeout(function () { controller.abort(); }, TIMEOUT_MS);
    options.credentials = 'same-origin';
    options.cache = 'no-store';
    options.signal = controller.signal;
    fetch('/api/save', options).then(function (response) {
      return response.json().then(function (body) {
        if (response.status !== 200) {
          cloudDone(request, cloudOutcome(response.status, body));
        } else if (body && typeof body.revision === 'number') {
          cloudDone(request, 'ok', body.revision, body.data ? JSON.stringify(body.data) : '');
        } else {
          cloudDone(request, 'failed');
        }
      }, function () { cloudDone(request, cloudOutcome(response.status)); });
    }, function () {
      cloudDone(request, 'unreachable');
    }).finally(function () { clearTimeout(timer); });
  }

  Module['ppAccounts'] = {
    show: function (wanted, isBusy, message, x, y, width) {
      if (!layer || !form || wanted !== kind) build(wanted);
      place(x, y, width);
      setBusy(isBusy);
      if (live.textContent !== message) live.textContent = message;
    },

    hide: function () {
      if (!layer) return;
      layer.remove();
      layer = form = live = null;
      kind = -1;
      busy = false;
      actions = [];
      Module['canvas'].focus({ preventScroll: true });
    },

    // "" when there is nothing.
    takeAction: function () {
      return actions.length ? JSON.stringify(actions.shift()) : '';
    },

    checkSession: function () {
      claimTab().then(function (mine) {
        if (mine) call('/api/session', {}, [200]);
        else done('otherTab');
      });
    },

    submit: function (wanted) {
      call(wanted === REGISTER ? '/api/register' : '/api/login', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json', 'X-PP-Request': '1' },
        body: JSON.stringify({ username: value('username'), password: value('password') })
      }, [200, 201]);
    },

    fetchSave: function (request) {
      cloud(request, {});
    },

    // `data` is already JSON, so it goes into the body as it is.
    putSave: function (request, baseRevision, mutationId, replace, data, keepalive) {
      cloud(request, {
        method: 'PUT',
        keepalive: keepalive,
        headers: { 'Content-Type': 'application/json', 'X-PP-Request': '1', 'X-PP-Session-Tag': sessionTag },
        body: '{"baseRevision":' + baseRevision + ',"mutationId":' + JSON.stringify(mutationId) +
          ',"replace":' + replace + ',"data":' + data + '}'
      });
    },

    takeCloudResult: function () {
      return cloudResults.length ? cloudResults.shift() : '';
    },

    // Answered "loggedOut" only when this browser's session is certainly not ours any more.
    logOut: function () {
      var controller = new AbortController();
      var timer = setTimeout(function () { controller.abort(); }, TIMEOUT_MS);
      fetch('/api/logout', {
        method: 'POST', credentials: 'same-origin', cache: 'no-store', signal: controller.signal,
        headers: { 'Content-Type': 'application/json', 'X-PP-Request': '1', 'X-PP-Session-Tag': sessionTag },
        body: '{}'
      }).then(function (response) {
        // 401: already over. 409: the cookie now belongs to a later login.
        var over = response.status === 204 || response.status === 401 || response.status === 409;
        if (over) sessionTag = '';
        done(over ? 'loggedOut' : outcome(response.status));
      }, function () {
        done('unreachable');
      }).finally(function () { clearTimeout(timer); });
    },

    takeResult: function () {
      var taken = result;
      result = '';
      return taken;
    }
  };
})();
