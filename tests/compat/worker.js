importScripts('/font.js');
measureFont(self.fonts, new OffscreenCanvas(256, 64))
  .then(result => postMessage(result), error => postMessage({error: String(error)}));
