// The browser half of AccountService, included when the game is built with PP_ACCOUNTS.
// The form is ordinary HTML over the canvas, so password managers, paste and screen readers
// work. What is typed stays here: the game only hears the username and the password's length.
(function () {
  var TIMEOUT_MS = 15000;

  var layer = null; // a 640x360 sheet laid over the game's picture
  var form = null;
  var live = null; // reads messages out
  var kind = -1; // 0 log in, 1 create account
  var busy = false;
  var actions = [];
  var result = '';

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
    form = element('form', { novalidate: '', class: wanted ? 'account-register' : 'account-login' });
    field('username', 'Username', 'text', 'username');
    field('password', 'Password', 'password', wanted ? 'new-password' : 'current-password');
    if (wanted) {
      field('confirm', 'Confirm password', 'password', 'new-password');
      button('submit', 'submit', 'Create Account');
      button('switch', 'button', 'Back to log in').onclick = function () { push('login'); };
    } else {
      button('submit', 'submit', 'Login');
      button('switch', 'button', 'Create Account').onclick = function () { push('register'); };
    }
    form.addEventListener('submit', function (event) {
      event.preventDefault(); // the page must not reload or send the fields itself
      push('submit');
    });
    form.addEventListener('keydown', function (event) {
      if (event.key === 'Escape' && kind === 1) push('login');
    });
    layer.replaceChildren(form, live);
    form.elements['username'].value = typed;
    form.elements['username'].focus({ preventScroll: true });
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

  function done(name, retryAfter) {
    result = JSON.stringify({ outcome: name, retryAfter: retryAfter || 0 });
    // After a refusal the password is typed again.
    if (name === 'badCredentials' && form) {
      var password = form.elements['password'];
      password.value = '';
      password.focus({ preventScroll: true });
    }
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

    submit: function (wanted) {
      var controller = new AbortController();
      var timer = setTimeout(function () { controller.abort(); }, TIMEOUT_MS);
      fetch(wanted ? '/api/register' : '/api/login', {
        method: 'POST',
        credentials: 'same-origin',
        signal: controller.signal,
        headers: { 'Content-Type': 'application/json', 'X-PP-Request': '1' },
        body: JSON.stringify({ username: value('username'), password: value('password') })
      }).then(function (response) {
        var name = outcome(response.status);
        if (name !== 'signedIn') {
          done(name, Number(response.headers.get('Retry-After')));
          return;
        }
        // A host with no API can answer 200 with a web page.
        return response.json().then(function (body) {
          done(body && body.accountId ? 'signedIn' : 'failed');
        }, function () { done('failed'); });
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
