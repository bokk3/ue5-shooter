// =============================================================================
// NOBLE FERMI // 6-DIGIT WEBSITE VERIFICATION CODE ENDPOINT
// POST /api/auth/verify
// Verifies the 6-digit code displayed on the website Operator Dossier to unlock
// full Client <-> Website deployment and cloud profile sync.
//
// Security:
//   - attempts are rate limited per account and per IP;
//   - a session token is only returned when the request already carries a valid
//     session (the normal game flow: login -> VERIFY_REQUIRED -> code). A code
//     submitted with just a callsign marks the account verified, but the player
//     must then sign in with the passkey. A guessed code never yields a session.
// =============================================================================

import {
  jsonResponse,
  handleOptions,
  getBearerToken,
  verifyJwt,
  signJwt,
  constantTimeEqual,
  clientIp,
  rateLimit,
  tooManyRequests,
  serverError
} from "../utils.js";
import { handleAuthMe } from "./me.js";

const FAILED = "Verification failed. Check the 6-digit code on the website Operator Dossier.";

export async function onRequestOptions() {
  return handleOptions();
}

export async function onRequestGet(context) {
  return handleAuthMe(context);
}

export async function onRequestPost(context) {
  try {
    const { request, env } = context;
    if (!env.DB) return serverError("Auth verify: DB binding missing", null);

    let body = {};
    try {
      const text = await request.text();
      if (text && text.trim().length > 0) body = JSON.parse(text) || {};
    } catch (e) {
      body = {};
    }

    const code = String(body.code || body.verification_code || "").trim();
    const identifier = String(body.identifier || body.callsign || body.email || "").trim();

    // No code submitted: behave like /api/auth/me (token telemetry)
    if (!code) return handleAuthMe(context);

    if (!(await rateLimit(env, `verify:ip:${clientIp(request)}`, 20, 900))) return tooManyRequests();

    // Who is verifying? A valid session wins over a typed identifier.
    let user = null;
    let hasSession = false;
    const token = getBearerToken(request);
    if (token) {
      const payload = await verifyJwt(token, env.JWT_SECRET);
      if (payload && payload.sub) {
        user = await env.DB.prepare(
          "SELECT id, callsign, email, is_verified, verification_code FROM users WHERE id = ? LIMIT 1"
        ).bind(String(payload.sub)).first();
        hasSession = Boolean(user);
      }
    }
    if (!user && identifier) {
      user = await env.DB.prepare(
        "SELECT id, callsign, email, is_verified, verification_code FROM users WHERE LOWER(callsign) = LOWER(?) OR LOWER(email) = LOWER(?) LIMIT 1"
      ).bind(identifier, identifier).first();
    }

    // Per-account limit (also counted for unknown identifiers, so both cases look alike)
    const acctKey = `verify:acct:${user ? user.id : identifier.toLowerCase()}`;
    if (!(await rateLimit(env, acctKey, 5, 900))) return tooManyRequests();

    const expectedCode = String(user?.verification_code || "").trim();
    if (!user || !/^\d{6}$/.test(code) || !expectedCode || !constantTimeEqual(code, expectedCode)) {
      return jsonResponse({ ok: false, error: FAILED }, 400);
    }

    const now = Math.floor(Date.now() / 1000);
    await env.DB.prepare(
      "UPDATE users SET is_verified = 1, last_login_at = ? WHERE id = ?"
    ).bind(now, user.id).run();

    if (!hasSession) {
      return jsonResponse({
        ok: false,
        verified: true,
        requires_login: true,
        error: "Code accepted. Sign in with your callsign and passkey to continue."
      }, 403);
    }

    const profile = await env.DB.prepare(
      "SELECT user_id, gold_balance, opal_balance, unlocked_items_json, equipped_loadout_json, login_streak, updated_at FROM profiles WHERE user_id = ? LIMIT 1"
    ).bind(user.id).first();

    const freshToken = await signJwt(
      { sub: user.id, callsign: user.callsign, email: user.email, iat: now, exp: now + 30 * 86400 },
      env.JWT_SECRET
    );

    return jsonResponse({
      ok: true,
      verified: true,
      requires_verification: false,
      token: freshToken,
      user: {
        id: user.id,
        callsign: user.callsign,
        email: user.email,
        is_verified: true,
        verification_code: expectedCode
      },
      profile
    }, 200);
  } catch (err) {
    return serverError("Auth verify error:", err);
  }
}
