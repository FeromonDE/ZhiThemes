  function hookHubTrace(exports, id) {
    if (APP !== 'hub' || String(id) !== '1650') return;
    var original = exports.fetchMetaUal;
    if (typeof original !== 'function' || original.__ztHubLocal) return;

    function wrapped(query, options) {
      if (!query || query.metaUalType !== 'GAME_HUB_SUGGESTIONS' || !query.npTitleId ||
          !options || options.isOffline !== false) {
        return original.apply(this, arguments);
      }
      // 'me' selects the local user who opened this Game Hub. Both objects
      // are request copies so the manager keeps its own state and settings.
      var localQuery = Object.assign({}, query, { accountId: 'me' });
      var localOptions = Object.assign({}, options, { isOffline: true });
      var result = original.call(this, localQuery, localOptions);
      result.then(function (cards) {
        log('HUBLOCAL ' + query.npTitleId + ' cards=' + (Array.isArray(cards) ? cards.length : 0), 'I');
      }, function () {
        log('HUBLOCAL ' + query.npTitleId + ' request failed', 'W');
      });
      return result;
    }
    wrapped.__ztHubLocal = true;
    try { exports.fetchMetaUal = wrapped; } catch (_) {}
    if (exports.fetchMetaUal === wrapped) log('HUBLOCAL offline recommendations ready', 'I');
  }
