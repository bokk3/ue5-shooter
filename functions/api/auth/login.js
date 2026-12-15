// =============================================================================
// NOBLE FERMI // OPERATOR AUTHENTICATION (LOGIN) ENDPOINT
// POST /api/auth/login
// Supports dual-mode authentication via either Callsign OR Tactical Email
// =============================================================================

import {
  jsonResponse,
  handleOptions,
  hashPassword,
  constantTimeEqual,
  signJwt,
  generateVerificationCode,
  clientIp,
  rateLimit,
  clearRateLimit,
  tooManyRequests,
  serverError
} from "../utils.js";

// Dummy salt/hash so unknown accounts cost the same PBKDF2 time as real ones.
const DUMMY_SALT = "00000000000000000000000000000000";

export async function onRequestOptions() {
  return handleOptions();
}

export async function onRequestPost(context) {
  try {
    const { request, env } = context;

    if (!env.DB) return serverError("Auth: DB binding missing", null);

    let body;
    try {
      body = await request.json();
    } catch (e) {
      return jsonResponse({ ok: false, error: "Invalid JSON request body." }, 400);
    }

    const identifier = (body.identifier || body.callsign || body.email || "").trim();
    const password = body.password || "";

    if (!identifier) {
      return jsonResponse({
        ok: false,
        error: "Please enter your Operator Callsign or Tactical Email."
      }, 400);
    }

    if (!password) {
      return jsonResponse({
        ok: false,
        error: "Passkey is required."
      }, 400);
    }

    const ip = clientIp(request);
    const acctKey = `login:acct:${identifier.toLowerCase()}`;
    if (!(await rateLimit(env, `login:ip:${ip}`, 30, 900)) || !(await rateLimit(env, acctKey, 10, 900))) {
      return tooManyRequests();
    }

    // 1. Look up user by callsign OR email
    const user = await env.DB.prepare(
      "SELECT id, callsign, email, password_hash, password_salt, is_verified, verification_code FROM users WHERE LOWER(callsign) = LOWER(?) OR LOWER(email) = LOWER(?) LIMIT 1"
    ).bind(identifier, identifier).first();

    // 2. Hash incoming password with stored salt & verify in constant time.
    //    Same message and similar timing whether or not the account exists.
    const computedHash = await hashPassword(password, user ? user.password_salt : DUMMY_SALT);
    if (!user || !constantTimeEqual(computedHash, user.password_hash)) {
      return jsonResponse({ ok: false, error: "Invalid callsign/email or passkey." }, 401);
    }
    await clearRateLimit(env, acctKey);

    const now = Math.floor(Date.now() / 1000);
    let verificationCode = user.verification_code;
    if (!verificationCode || verificationCode.length < 4) {
      verificationCode = generateVerificationCode();
      await env.DB.prepare(
        "UPDATE users SET last_login_at = ?, verification_code = ? WHERE id = ?"
      ).bind(now, verificationCode, user.id).run();
    } else {
      await env.DB.prepare(
        "UPDATE users SET last_login_at = ? WHERE id = ?"
      ).bind(now, user.id).run();
    }

    // 4. Retrieve associated operator profile
    let profile = await env.DB.prepare(
      "SELECT user_id, gold_balance, opal_balance, unlocked_items_json, equipped_loadout_json, login_streak, updated_at FROM profiles WHERE user_id = ?"
    ).bind(user.id).first();

    if (!profile) {
      const defaultUnlockedJson = JSON.stringify([
        "camo_digital", "headgear_fast", "vest_level4", "weapon_steel",
        "Camo_0", "Headgear_0", "Armor_0", "WeaponFinish_0"
      ]);
      const defaultEquippedJson = JSON.stringify({
        camo: 0, headgear: 0, armor: 0, weaponFinish: 0, theater: 0
      });

      await env.DB.prepare(
        "INSERT INTO profiles (user_id, gold_balance, opal_balance, unlocked_items_json, equipped_loadout_json, login_streak, updated_at) VALUES (?, 1500, 50, ?, ?, 1, ?)"
      ).bind(user.id, defaultUnlockedJson, defaultEquippedJson, now).run();

      profile = {
        user_id: user.id,
        gold_balance: 1500,
        opal_balance: 50,
        unlocked_items_json: defaultUnlockedJson,
        equipped_loadout_json: defaultEquippedJson,
        login_streak: 1,
        updated_at: now
      };
    }

    // 5. Issue 30-day HMAC-SHA256 JWT
    const token = await signJwt(
      {
        sub: user.id,
        callsign: user.callsign,
        email: user.email,
        iat: now,
        exp: now + 30 * 86400
      },
      env.JWT_SECRET
    );

    const isVerified = Boolean(user.is_verified);

    return jsonResponse({
      ok: true,
      requires_verification: !isVerified,
      token,
      user: {
        id: user.id,
        callsign: user.callsign,
        email: user.email,
        is_verified: isVerified,
        verification_code: verificationCode
      },
      profile
    }, 200);

  } catch (err) {
    return serverError("Auth login error:", err);
  }
}
