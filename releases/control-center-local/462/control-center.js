  if (globalThis.__themeApp === 'cc') {
    var ccOriginalCall = Function.prototype.call;
    function ccLog(message) {
      try { console.log('THEME [cc] I CCLOCAL ' + message); } catch (_) {}
    }
    function installOfflineManager(module) {
      var exports = module.exports;
      var Manager = exports && exports.default;
      if (typeof Manager !== 'function') { ccLog('manager export unavailable'); return; }
      if (Manager.__ztControlCenter) return;
      function LocalManager() {
        var instance = Reflect.construct(Manager, Array.prototype.slice.call(arguments), new.target || LocalManager);
        var start = instance.start;
        if (typeof start !== 'function') return instance;
        instance.start = function (query, callbacks) {
          if (!query || !query.npTitleId || query.isOffline) return start.apply(this, arguments);
          var request = Object.assign({}, query, { isOffline: true });
          ccLog(query.npTitleId + ' using local trophies');
          if (!callbacks || typeof callbacks.onUpdate !== 'function') return start.call(this, request, callbacks);
          var onUpdate = callbacks.onUpdate;
          var traced = Object.assign({}, callbacks, { onUpdate: function (cards) {
            ccLog(query.npTitleId + ' cards=' + (Array.isArray(cards) ? cards.length : 0));
            return onUpdate.apply(this, arguments);
          } });
          return start.call(this, request, traced);
        };
        return instance;
      }
      LocalManager.prototype = Manager.prototype;
      LocalManager.__ztControlCenter = true;
      try { exports.default = LocalManager; } catch (_) {}
      ccLog(exports.default === LocalManager ? 'offline manager ready' : 'manager export read-only');
    }
    function ccIntercept(receiver, module, exports, require) {
      if (arguments.length === 4 && receiver === exports && module && module.exports === exports &&
          typeof require === 'function' && require.m && typeof require.m[2044] === 'function') {
        Function.prototype.call = ccOriginalCall;
        if (module.i === 2044) {
          var result = ccOriginalCall.apply(this, arguments);
          installOfflineManager(module);
          return result;
        }
        var factory = require.m[2044];
        require.m[2044] = function (target) {
          var result = factory.apply(this, arguments);
          installOfflineManager(target);
          return result;
        };
      }
      return ccOriginalCall.apply(this, arguments);
    }
    Function.prototype.call = ccIntercept;
    setTimeout(function () {
      if (Function.prototype.call === ccIntercept) {
        Function.prototype.call = ccOriginalCall;
        ccLog('module loader unavailable');
      }
    }, 5000);
    return;
  }
