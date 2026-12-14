// Links to the former single-page hub (/#matches, /#player/Name, ...) now live under /hub.
(function(){
  function forward(){
    var h=location.hash.slice(1);
    if(/^(overview|matches|rankings|players|player\/.+)$/.test(h))location.replace('/hub'+location.hash);
  }
  forward();
  window.addEventListener('hashchange',forward);
})();
