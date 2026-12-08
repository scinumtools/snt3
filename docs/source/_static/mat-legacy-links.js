// Keep bookmarks to sections split out of the MAT overview working.
(() => {
  const destinations = {
    model: "model.html#model",
    "formula-syntax": "model.html#formula-syntax",
    normalization: "model.html#normalization",
    "matter-semantics": "model.html#matter-semantics",
    "typed-results": "model.html#typed-results",
    "standalone-use": "usage.html#standalone-use",
    "application-facade-python-and-cli": "workflows.html#use-the-application-facade",
    "physical-assumptions-and-limits": "limits.html",
    "compiled-reference-data": "limits.html#compiled-reference-data",
    "model-limits": "limits.html#model-limits",
  };

  function followLegacyLink() {
    const path = window.location.pathname;
    if (!path.endsWith("/modules/mat/index.html") &&
        !path.endsWith("/modules/mat/")) return;
    const fragment = window.location.hash.slice(1);
    if (!Object.hasOwn(destinations, fragment)) return;
    const destination = new URL(destinations[fragment], window.location.href);
    destination.search = window.location.search;
    window.location.replace(destination.href);
  }

  window.addEventListener("hashchange", followLegacyLink);
  followLegacyLink();
})();
