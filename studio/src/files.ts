// Files built into the page, so it also opens with a double-click, where a browser may not load them from disk.
/** The bytes of a "data:...;base64,..." address */
export function bytes(dataUrl: string) {
  const s = atob(dataUrl.slice(dataUrl.indexOf(",") + 1)), b = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) b[i] = s.charCodeAt(i);
  return b;
}
/** Where a file to download lies: next to the built app, or in the project folder when SANKET-Studio.html is opened from there */
export const fileLink = (p: string) => (/SANKET-Studio\.html$/i.test(decodeURIComponent(location.pathname)) ? "./" + p.replace(/^cad\//, "cad/out/") : "./" + p);
