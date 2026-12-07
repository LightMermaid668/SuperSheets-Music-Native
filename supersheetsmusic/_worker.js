export default {
    async fetch(request, env, ctx) {
        const url = new URL(request.url);
        let pathname = url.pathname;

        if (pathname.startsWith('/')) {
            pathname = pathname.slice(''.length);
        } else if (pathname === '') {
            pathname = '/';
        }
        if (!pathname || pathname === '') {
            pathname = '/';
        }

        const assetUrl = new URL(pathname, url.origin);
        let response = await env.ASSETS.fetch(assetUrl, request);

        if (response.status === 404 && !pathname.includes('.')) {
            response = await env.ASSETS.fetch(new URL('/index.html', url.origin), request);
            pathname = '/index.html';
        }

        const headers = new Headers(response.headers);
        const ext = pathname.split('.').pop();

        if (pathname.endsWith('.html') || pathname === '/') {
            headers.set('Cache-Control', 'no-cache');
        } else if (['js', 'css'].includes(ext)) {
            headers.set('Cache-Control', 'public, max-age=3600');
        } else if (['png', 'jpg', 'jpeg', 'gif', 'ico', 'svg', 'webp', 'woff2', 'json'].includes(ext)) {
            headers.set('Cache-Control', 'public, max-age=31536000, immutable');
        }

        headers.set('X-Content-Type-Options', 'nosniff');
        headers.set('X-Frame-Options', 'DENY');
        headers.set('Referrer-Policy', 'strict-origin-when-cross-origin');
        headers.set('Permissions-Policy', 'camera=(self),microphone=()');

        return new Response(response.body, {
            status: response.status,
            statusText: response.statusText,
            headers
        });
    }
};
