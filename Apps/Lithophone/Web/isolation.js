// The service worker that index.html registers where the host does not send the
// headers threads need, as on GitHub Pages: it adds them to what the host sends.
// It keeps no copies.

self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', event => event.waitUntil(self.clients.claim()));

self.addEventListener('fetch', event =>
{
    const {request} = event;

    if (new URL(request.url).origin !== self.location.origin)
        return;

    // Only a same-origin request may be made with this one; devtools sends others.
    if (request.cache === 'only-if-cached' && request.mode !== 'same-origin')
        return;

    event.respondWith(isolated(request));
});

async function isolated(request)
{
    const response = await fetch(request);

    // A redirect, which the browser follows by itself, and comes back here.
    if (response.status === 0)
        return response;

    const headers = new Headers(response.headers);
    headers.set('Cross-Origin-Opener-Policy', 'same-origin');
    headers.set('Cross-Origin-Embedder-Policy', 'require-corp');
    headers.set('Cross-Origin-Resource-Policy', 'same-origin');

    const {status, statusText} = response;
    return new Response(response.body, {status, statusText, headers});
}
