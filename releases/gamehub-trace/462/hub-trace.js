  var hubTraceSequence = 0;
  function hookHubTrace(exports, id) {
    if (APP !== 'hub') return;
    var hooks = {
      810: ['getLazyBodyScenes', 'sceneList'],
      2109: ['default', 'sceneCreated'],
      440: ['fetchStrandUams', 'strand'],
      1650: ['fetchMetaUal', 'suggestions'],
      209: ['fetchSuggestedTrophies', 'localTrophies']
    };
    var hook = hooks[id];
    if (!hook) return;
    var original = exports[hook[0]];
    if (typeof original !== 'function' || original.__ztHubTrace) return;
    var kind = hook[1];
    function write(event, details) {
      try { log('HUBTRACE ' + event + ' ' + JSON.stringify(details), 'I'); } catch (_) {}
    }
    function safeError(e) {
      var code = e && (e.code || e.errorCode || e.status || e.statusCode);
      if (typeof code === 'number' || typeof code === 'string' && /^[A-Z0-9_+-]{1,60}$/i.test(code)) return code;
      if (typeof e === 'number') return e;
      return e ? 'unspecified' : 'empty';
    }
    function wrapped(input, options) {
      if ((kind === 'suggestions' || kind === 'localTrophies') &&
          (!input || input.metaUalType !== 'GAME_HUB_SUGGESTIONS')) return original.apply(this, arguments);
      try {
        var props = input || {};
        var catalog = props.catalogData || {};
        var user = props.userInfo || {};
        var account = props.accountId || user.accountId;
        var request = {
          n: ++hubTraceSequence,
          appUser: typeof T.trophyUser === 'number' ? T.trophyUser : null,
          user: options && typeof options.userId === 'number' ? options.userId : null,
          title: props.npTitleId || catalog.npTitleId || null,
          account: !account ? 'empty' : account === 'me' ? 'me' : 'explicit',
          platform: props.titlePlatform || catalog.titlePlatform || null,
          installed: catalog.context && catalog.context.isInstalled,
          signedIn: props.signedIn,
          connected: props.connected,
          subAccount: user.isSubAccount,
          offline: options && options.isOffline,
          localMode: options && options.localMode,
          hideActivities: !!THEME.hideActivities
        };
      } catch (_) { return original.apply(this, arguments); }
      write(kind + '.start', request);
      var params = arguments;
      if (kind === 'suggestions' && options && typeof options.onError === 'function') {
        var onError = options.onError;
        var copied = Object.assign({}, options, { onError: function (e) {
          write(kind + '.onError', { n: request.n, code: safeError(e) });
          return onError.apply(this, arguments);
        } });
        params = Array.prototype.slice.call(arguments);
        params[1] = copied;
      }
      var result;
      try { result = original.apply(this, params); } catch (e) {
        write(kind + '.throw', { n: request.n, code: safeError(e) });
        throw e;
      }
      if (kind === 'strand' || kind === 'suggestions' || kind === 'localTrophies') {
        function success(value) {
          try {
            var items = Array.isArray(value) ? value : value && value.uams;
            var details = { n: request.n, count: Array.isArray(items) ? items.length : null };
            if (kind === 'localTrophies' && Array.isArray(items)) {
              details.eligible = items.filter(function (item) {
                return item && item.trophyConf && !item.trophyConf.hidden && item.trophyRecord && !item.trophyRecord.unlocked;
              }).length;
            }
            write(kind + '.done', details);
          } catch (_) {}
        }
        try {
          if (result && typeof result.then === 'function') result.then(success, function (e) {
            write(kind + '.error', { n: request.n, code: safeError(e) });
          });
          else success(result);
        } catch (_) {}
      }
      return result;
    }
    wrapped.__ztHubTrace = true;
    try { exports[hook[0]] = wrapped; } catch (_) {}
    write('hook', { module: id, operation: kind, installed: exports[hook[0]] === wrapped });
  }
