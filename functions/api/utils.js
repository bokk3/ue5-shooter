// =============================================================================
// NOBLE FERMI // CLOUDFLARE EDGE WEBCRYPTO & AUTH UTILITIES
// Zero external npm dependencies — uses native WebCrypto SubtleCrypto APIs
// =============================================================================

// JWT_SECRET must be set as an encrypted Cloudflare Pages secret
// (`wrangler pages secret put JWT_SECRET`). Never put it in wrangler.toml or the
// source: without a configured secret, tokens are neither signed nor accepted.
function requireJwtSecret(secret) {
  if (typeof secret !== "string" || secret.length < 32) {
    throw new Error("JWT_SECRET is not configured on this environment.");
  }
  return secret;
}

// CORS is handled in ./_middleware.js (allow-list of our own origins).

export function jsonResponse(data, status = 200) {
  return new Response(JSON.stringify(data), {
    status,
    headers: {
      "Content-Type": "application/json",
      "Cache-Control": "no-store"
    }
  });
}

export function handleOptions() {
  return new Response(null, { status: 204 });
}

/** Generic 500: details go to the Cloudflare log, never to the client. */
export function serverError(where, err) {
  console.error(where, err);
  return jsonResponse({ ok: false, error: "Service temporarily unavailable. Please try again." }, 500);
}

/** 6-digit code from the platform CSPRNG (rejection sampling, no modulo bias). */
export function generateVerificationCode() {
  const buf = new Uint32Array(1);
  const limit = Math.floor(0x100000000 / 900000) * 900000;
  do { crypto.getRandomValues(buf); } while (buf[0] >= limit);
  return String(100000 + (buf[0] % 900000));
}

export function clientIp(request) {
  return request.headers.get("CF-Connecting-IP") || "unknown";
}

// -----------------------------------------------------------------------------
// Rate limiting (fixed window, stored in D1)
// -----------------------------------------------------------------------------
let rateTableReady = null;
function ensureRateTable(env) {
  if (!rateTableReady) {
    rateTableReady = env.DB.prepare(
      "CREATE TABLE IF NOT EXISTS rate_limits (key TEXT PRIMARY KEY, count INTEGER NOT NULL, reset_at INTEGER NOT NULL)"
    ).run().catch((e) => { rateTableReady = null; throw e; });
  }
  return rateTableReady;
}

/**
 * Counts one hit for `key`. Returns true while the key is within `limit` hits per
 * `windowSec` seconds, false once it is over (the caller answers 429).
 */
export async function rateLimit(env, key, limit, windowSec) {
  await ensureRateTable(env);
  const now = Math.floor(Date.now() / 1000);
  const row = await env.DB.prepare(
    `INSERT INTO rate_limits (key, count, reset_at) VALUES (?1, 1, ?2)
     ON CONFLICT(key) DO UPDATE SET
       count = CASE WHEN rate_limits.reset_at <= ?3 THEN 1 ELSE rate_limits.count + 1 END,
       reset_at = CASE WHEN rate_limits.reset_at <= ?3 THEN ?2 ELSE rate_limits.reset_at END
     RETURNING count`
  ).bind(key, now + windowSec, now).first();
  // Opportunistic cleanup of expired windows (about 1 in 50 requests)
  if (Math.random() < 0.02) {
    await env.DB.prepare("DELETE FROM rate_limits WHERE reset_at <= ?").bind(now).run();
  }
  return !row || row.count <= limit;
}

/** Resets a key, e.g. the per-account login counter after a successful login. */
export async function clearRateLimit(env, key) {
  await ensureRateTable(env);
  await env.DB.prepare("DELETE FROM rate_limits WHERE key = ?").bind(key).run();
}

export function tooManyRequests() {
  return jsonResponse({ ok: false, error: "Too many attempts. Please wait a few minutes and try again." }, 429);
}

export function bufferToHex(buffer) {
  return [...new Uint8Array(buffer)]
    .map(b => b.toString(16).padStart(2, '0'))
    .join('');
}

export function hexToBytes(hex) {
  const bytes = new Uint8Array(hex.length / 2);
  for (let i = 0; i < bytes.length; i++) {
    bytes[i] = parseInt(hex.substr(i * 2, 2), 16);
  }
  return bytes;
}

export function generateSalt() {
  const salt = new Uint8Array(16);
  crypto.getRandomValues(salt);
  return bufferToHex(salt);
}

export async function hashPassword(password, saltHex) {
  const enc = new TextEncoder();
  const saltBytes = hexToBytes(saltHex);
  const keyMaterial = await crypto.subtle.importKey(
    "raw",
    enc.encode(password),
    { name: "PBKDF2" },
    false,
    ["deriveBits"]
  );
  const derivedBits = await crypto.subtle.deriveBits(
    {
      name: "PBKDF2",
      salt: saltBytes,
      iterations: 100000,
      hash: "SHA-256"
    },
    keyMaterial,
    256
  );
  return bufferToHex(derivedBits);
}

export function constantTimeEqual(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string') return false;
  if (a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) {
    diff |= a.charCodeAt(i) ^ b.charCodeAt(i);
  }
  return diff === 0;
}

export function base64UrlEncode(strOrBuffer) {
  let base64;
  if (typeof strOrBuffer === 'string') {
    base64 = btoa(unescape(encodeURIComponent(strOrBuffer)));
  } else {
    const bytes = new Uint8Array(strOrBuffer);
    let binary = '';
    for (let i = 0; i < bytes.byteLength; i++) {
      binary += String.fromCharCode(bytes[i]);
    }
    base64 = btoa(binary);
  }
  return base64.replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}

export function base64UrlDecode(str) {
  let base64 = str.replace(/-/g, '+').replace(/_/g, '/');
  while (base64.length % 4) {
    base64 += '=';
  }
  const binary = atob(base64);
  const bytes = new Uint8Array(binary.length);
  for (let i = 0; i < binary.length; i++) {
    bytes[i] = binary.charCodeAt(i);
  }
  return new TextDecoder().decode(bytes);
}

export async function signJwt(payload, secret) {
  const enc = new TextEncoder();
  const secretKey = requireJwtSecret(secret);
  const header = { alg: "HS256", typ: "JWT" };
  const encodedHeader = base64UrlEncode(JSON.stringify(header));
  const encodedPayload = base64UrlEncode(JSON.stringify(payload));
  const dataToSign = `${encodedHeader}.${encodedPayload}`;

  const key = await crypto.subtle.importKey(
    "raw",
    enc.encode(secretKey),
    { name: "HMAC", hash: "SHA-256" },
    false,
    ["sign"]
  );
  const signature = await crypto.subtle.sign("HMAC", key, enc.encode(dataToSign));
  const encodedSignature = base64UrlEncode(signature);
  return `${dataToSign}.${encodedSignature}`;
}

export async function verifyJwt(token, secret) {
  try {
    if (!token || typeof token !== 'string') return null;
    const parts = token.split('.');
    if (parts.length !== 3) return null;
    const [headerB64, payloadB64, signatureB64] = parts;
    const dataToVerify = `${headerB64}.${payloadB64}`;

    const enc = new TextEncoder();
    const secretKey = requireJwtSecret(secret);
    const key = await crypto.subtle.importKey(
      "raw",
      enc.encode(secretKey),
      { name: "HMAC", hash: "SHA-256" },
      false,
      ["verify"]
    );

    let sigBase64 = signatureB64.replace(/-/g, '+').replace(/_/g, '/');
    while (sigBase64.length % 4) sigBase64 += '=';
    const sigBinary = atob(sigBase64);
    const sigBytes = new Uint8Array(sigBinary.length);
    for (let i = 0; i < sigBinary.length; i++) {
      sigBytes[i] = sigBinary.charCodeAt(i);
    }

    const isValid = await crypto.subtle.verify("HMAC", key, sigBytes, enc.encode(dataToVerify));
    if (!isValid) return null;

    const payload = JSON.parse(base64UrlDecode(payloadB64));
    const now = Math.floor(Date.now() / 1000);
    if (payload.exp && payload.exp < now) {
      return null;
    }
    return payload;
  } catch (e) {
    return null;
  }
}

export function getBearerToken(request) {
  const authHeader = request.headers.get("Authorization");
  if (!authHeader) return null;
  const match = authHeader.match(/^Bearer\s+(.+)$/i);
  return match ? match[1].trim() : null;
}
