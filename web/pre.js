// Runs before the game. The browser build's files live in memory, so this copies the save
// folder in from IndexedDB before main() and back out whenever the game asks.
(function () {
  // SDL_GetPrefPath() puts every game's folder under here.
  var ROOT = '/libsdl';
  // Some browsers can leave a database request unanswered. Don't wait for ever.
  var LOAD_TIMEOUT_MS = 10000;

  var syncing = false;
  var again = false;  // files changed while a sync was running
  var failed = false;

  var saves = Module['ppSaves'] = {
    // False until the stored files have been read. Syncing out makes the database match
    // memory, so doing that without having read it would delete the player's save.
    readable: false,

    commit: function () {
      if (!saves.readable) return;
      if (syncing) {
        again = true;
        return;
      }
      syncing = true;
      FS.syncfs(false, function (error) {
        syncing = false;
        if (error) {
          failed = true;
          console.error('Could not write saves to browser storage: ' + error);
          IDBFS.quit();  // a lost connection is reopened by the next sync
        }
        if (again) {
          again = false;
          saves.commit();
        }
      });
    },

    takeFailure: function () {
      var result = failed;
      failed = false;
      return result;
    }
  };

  function load() {
    var waiting = true;
    var timer = null;

    function finish(error) {
      if (!waiting) return;  // too late: the game has started without the saves
      waiting = false;
      clearTimeout(timer);
      saves.readable = !error;
      if (error) console.error('Could not read saves from browser storage: ' + error);
      removeRunDependency('pp-saves');
    }

    addRunDependency('pp-saves');  // holds back main()
    try {
      if (!window.indexedDB) throw new Error('IndexedDB is not available');
      FS.mkdir(ROOT);
      FS.mount(IDBFS, {}, ROOT);
      timer = setTimeout(function () { finish(new Error('timed out')); }, LOAD_TIMEOUT_MS);
      FS.syncfs(true, finish);
    } catch (error) {
      finish(error);
    }
  }

  if (typeof Module['preRun'] === 'function') Module['preRun'] = [Module['preRun']];
  Module['preRun'] = Module['preRun'] || [];
  Module['preRun'].push(load);
})();
