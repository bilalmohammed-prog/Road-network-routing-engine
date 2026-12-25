'use strict';

// Runs the C++ engine in the browser. Offers the same functions as
// web/engine.js, which talks to the local server instead.
const engine = (() => {
  const files = ['network.graph', 'network.ch'];
  let module = null;

  /** Downloads one gzipped file, reporting the bytes received so far. */
  async function download(name, onBytes) {
    const response = await fetch(`data/${name}.gz`);
    if (!response.ok) throw new Error(`the download answered ${response.status}`);
    let received = 0;
    const counter = new TransformStream({
      transform(chunk, controller) {
        received += chunk.byteLength;
        onBytes(received, Number(response.headers.get('Content-Length')));
        controller.enqueue(chunk);
      },
    });
    const unzipped = response.body.pipeThrough(counter)
      .pipeThrough(new DecompressionStream('gzip'));
    return new Uint8Array(await new Response(unzipped).arrayBuffer());
  }

  function call(name, types, args) {
    const answer = JSON.parse(module.ccall(name, 'string', types, args));
    if (answer.error) throw new Error(answer.error);
    return answer;
  }

  return {
    async load(onProgress) {
      const progress = files.map(() => ({ received: 0, total: 0 }));
      const report = (i) => (received, total) => {
        progress[i] = { received, total };
        const sum = (key) => progress.reduce((value, file) => value + file[key], 0);
        if (progress.every((file) => file.total > 0)) onProgress(sum('received') / sum('total'));
      };
      const [instance, ...contents] = await Promise.all([
        createRoutingModule(),
        ...files.map((name, i) => download(name, report(i))),
      ]);
      module = instance;
      files.forEach((name, i) => module.FS.writeFile(name, contents[i]));
      const info = call('demo_load', ['string', 'string'], files);
      files.forEach((name) => module.FS.unlink(name)); // the engine has its own copy
      return info;
    },
    /** Mean query times over random routes. Only this version offers it. */
    async benchmark(routes, slowRoutes, seed) {
      return call('demo_benchmark', Array(3).fill('number'), [routes, slowRoutes, seed]);
    },
    async route(from, to) {
      return call('demo_route', Array(4).fill('number'), [...from, ...to]);
    },
  };
})();
