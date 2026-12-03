function runWpt(name) {
  return new Promise((resolve, reject) => {
    const frame = document.createElement('iframe');
    frame.hidden = true;
    const finish = () => {
      clearTimeout(timeout);
      window.removeEventListener('message', receive);
      frame.remove();
    };
    function receive(event) {
      if (event.source !== frame.contentWindow || event.origin !== location.origin ||
          event.data?.type !== 'complete') return;
      const {status, tests} = event.data;
      finish();
      resolve({file: name, status: status.status, tests: tests.map(t => ({name: t.name, status: t.status}))});
    }
    const timeout = setTimeout(() => { finish(); reject(new Error('WPT timed out: ' + name)); }, 12000);
    window.addEventListener('message', receive);
    frame.src = '/css/css-font-loading/' + name;
    document.body.append(frame);
  });
}

export async function upstreamChecks() {
  const wpt = [];
  for (const name of ['fontface-invalid-arraybuffer.html', 'fontfacesetloadevent-constructor.html'])
    wpt.push(await runWpt(name));
  const {load} = await import('/botd.js');
  const detector = await load({monitoring: false});
  return {wpt, botd: {version: '2.0.0', result: detector.detect()}};
}
