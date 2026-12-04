// =============================================================================
// NOBLE FERMI // API MIDDLEWARE: CORS allow-list
// The website calls the API same-origin and the UE client is not a browser, so
// cross-origin access is only granted to our own Pages domains and localhost.
// =============================================================================

const ALLOWED_ORIGIN = /^https:\/\/([a-z0-9-]+\.)?noble-fermi\.pages\.dev$|^http:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/;

function corsHeaders(origin) {
  const h = {
    "Access-Control-Allow-Methods": "GET, POST, OPTIONS",
    "Access-Control-Allow-Headers": "Content-Type, Authorization, X-Requested-With",
    "Access-Control-Max-Age": "86400",
    "Vary": "Origin"
  };
  if (origin && ALLOWED_ORIGIN.test(origin)) h["Access-Control-Allow-Origin"] = origin;
  return h;
}

export async function onRequest(context) {
  const origin = context.request.headers.get("Origin") || "";
  if (context.request.method === "OPTIONS") {
    return new Response(null, { status: 204, headers: corsHeaders(origin) });
  }
  const res = await context.next();
  const out = new Response(res.body, res);
  for (const [k, v] of Object.entries(corsHeaders(origin))) out.headers.set(k, v);
  return out;
}
