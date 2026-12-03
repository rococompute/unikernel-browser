// Shared by the top-level document, the iframe, and the dedicated worker.
async function measureFont(fonts, canvas) {
  const face = new FontFace('GuestFixture', 'url(/font.ttf)');
  await face.load();
  fonts.add(face);
  const ctx = canvas.getContext('2d');
  ctx.font = '28px GuestFixture';
  const text = 'Kykeon café 42';
  const metrics = ctx.measureText(text);
  ctx.fillText(text, 4, 40);
  const pixels = ctx.getImageData(0, 0, canvas.width, canvas.height).data;
  const digest = await crypto.subtle.digest('SHA-256', pixels);
  return {
    loaded: face.status === 'loaded' && fonts.check(ctx.font, text),
    width: metrics.width,
    paintedPixels: pixels.filter((v, i) => i % 4 === 3 && v !== 0).length,
    rgbaSha256: Array.from(new Uint8Array(digest), v => v.toString(16).padStart(2, '0')).join('')
  };
}
