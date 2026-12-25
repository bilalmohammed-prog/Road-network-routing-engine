'use strict';

// Talks to the local C++ server. The public site replaces this file with
// wasm/engine.js, which offers the same functions.
const engine = (() => {
  async function fetchJson(url) {
    const response = await fetch(url);
    if (!response.ok) throw new Error(`the server answered ${response.status}`);
    return response.json();
  }
  const format = (point) => point.map((degrees) => degrees.toFixed(7)).join(',');
  return {
    load: () => fetchJson('/api/info'),
    route: (from, to) => fetchJson(`/api/route?from=${format(from)}&to=${format(to)}`),
  };
})();
