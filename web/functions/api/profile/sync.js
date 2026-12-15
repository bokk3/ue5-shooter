// =============================================================================
// NOBLE FERMI // OPERATOR PROFILE SYNCHRONIZATION ENDPOINT
// POST /api/profile/sync
// Bridges the UE client economy with Cloudflare D1. The server is authoritative:
// it charges for unlocks itself and caps how fast balances may grow (economy.js).
// The response is the stored profile; the client applies it as the truth.
// =============================================================================

import {
  jsonResponse,
  handleOptions,
  getBearerToken,
  verifyJwt,
  rateLimit,
  tooManyRequests,
  serverError
} from "../utils.js";
import { mergeSync, DEFAULT_UNLOCKS, DEFAULT_LOADOUT } from "../economy.js";

export async function onRequestOptions() {
  return handleOptions();
}

export async function onRequestPost(context) {
  try {
    const { request, env } = context;
    if (!env.DB) return serverError("Profile sync: DB binding missing", null);

    const token = getBearerToken(request);
    const payload = token ? await verifyJwt(token, env.JWT_SECRET) : null;
    if (!payload || !payload.sub) {
      return jsonResponse({ ok: false, error: "Invalid or expired session. Please sign in again." }, 401);
    }
    const userId = String(payload.sub);

    if (!(await rateLimit(env, `sync:user:${userId}`, 30, 60))) return tooManyRequests();

    let body;
    try {
      body = await request.json();
    } catch (e) {
      return jsonResponse({ ok: false, error: "Invalid JSON sync payload." }, 400);
    }
    if (!body || typeof body !== "object") body = {};

    const now = Math.floor(Date.now() / 1000);
    const existing = await env.DB.prepare(
      "SELECT user_id, gold_balance, opal_balance, unlocked_items_json, equipped_loadout_json, login_streak, updated_at FROM profiles WHERE user_id = ?"
    ).bind(userId).first();

    let unlocked = [];
    try {
      const arr = JSON.parse(existing?.unlocked_items_json || "[]");
      if (Array.isArray(arr)) unlocked = arr.map(String);
    } catch {}

    const stored = existing
      ? {
          gold: existing.gold_balance || 0,
          opals: existing.opal_balance || 0,
          unlocked,
          loadoutJson: existing.equipped_loadout_json || JSON.stringify(DEFAULT_LOADOUT),
          streak: existing.login_streak || 1,
          updatedAt: existing.updated_at || now
        }
      : {
          gold: 1500,
          opals: 50,
          unlocked: [...DEFAULT_UNLOCKS],
          loadoutJson: JSON.stringify(DEFAULT_LOADOUT),
          streak: 1,
          updatedAt: now
        };

    const merged = mergeSync(stored, body, now);
    const unlockedJson = JSON.stringify(merged.unlocked);

    if (existing) {
      await env.DB.prepare(
        `UPDATE profiles
         SET gold_balance = ?, opal_balance = ?, unlocked_items_json = ?, equipped_loadout_json = ?, login_streak = ?, updated_at = ?
         WHERE user_id = ?`
      ).bind(merged.gold, merged.opals, unlockedJson, merged.loadoutJson, merged.streak, now, userId).run();
    } else {
      const user = await env.DB.prepare("SELECT id FROM users WHERE id = ?").bind(userId).first();
      if (!user) return jsonResponse({ ok: false, error: "Invalid or expired session. Please sign in again." }, 401);
      await env.DB.prepare(
        `INSERT INTO profiles (user_id, gold_balance, opal_balance, unlocked_items_json, equipped_loadout_json, login_streak, updated_at)
         VALUES (?, ?, ?, ?, ?, ?, ?)`
      ).bind(userId, merged.gold, merged.opals, unlockedJson, merged.loadoutJson, merged.streak, now).run();
    }

    if (merged.rejected.length || merged.capped) {
      console.warn("Profile sync adjusted", { userId, rejected: merged.rejected, capped: merged.capped });
    }

    return jsonResponse({
      ok: true,
      adjusted: merged.rejected.length > 0 || merged.capped,
      profile: {
        user_id: userId,
        gold_balance: merged.gold,
        opal_balance: merged.opals,
        unlocked_items_json: unlockedJson,
        equipped_loadout_json: merged.loadoutJson,
        login_streak: merged.streak,
        updated_at: now
      }
    }, 200);
  } catch (err) {
    return serverError("Profile sync error:", err);
  }
}
