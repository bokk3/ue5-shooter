// =============================================================================
// NOBLE FERMI // SERVER-SIDE ECONOMY RULES
// Mirrors UFPSEconomySubsystem::InitializeCatalog(). Keep both in sync.
//
// There is no authoritative game server yet, so the cloud cannot *prove* that
// gold was earned in a match. Until it can, the server:
//   - only accepts catalog items, and charges their price itself;
//   - accepts any spending, but caps earning at a plausible rate per hour.
// =============================================================================

/** itemId -> { gold, opal } (cost in either currency; 0/0 = free default). */
export const CATALOG = {
  camo_digital: { gold: 0, opal: 0 },
  camo_woodland: { gold: 2000, opal: 30 },
  camo_desert: { gold: 2500, opal: 40 },
  camo_blackout: { gold: 3500, opal: 60 },
  headgear_fast: { gold: 0, opal: 0 },
  headgear_quadnods: { gold: 3000, opal: 50 },
  headgear_balaclava: { gold: 1800, opal: 25 },
  headgear_cap: { gold: 1200, opal: 20 },
  vest_level4: { gold: 0, opal: 0 },
  vest_jpc: { gold: 2200, opal: 35 },
  vest_recon: { gold: 2800, opal: 45 },
  weapon_steel: { gold: 0, opal: 0 },
  weapon_cerakote: { gold: 1800, opal: 30 },
  weapon_carbon: { gold: 3200, opal: 50 },
  weapon_damascene: { gold: 6500, opal: 90 },
};

/** Always unlocked (catalog defaults + legacy website slot ids). */
export const DEFAULT_UNLOCKS = [
  "camo_digital", "headgear_fast", "vest_level4", "weapon_steel",
  "Camo_0", "Headgear_0", "Armor_0", "WeaponFinish_0",
];

export const DEFAULT_LOADOUT = { camo: 0, headgear: 0, armor: 0, weaponFinish: 0, theater: 0 };

// Earning caps. Daily bounties pay ~4–5k gold, the wheel up to 2.5k, combat
// accolades a few hundred per match, so 10k gold / 60 opals per hour of wall
// clock is generous for real play and stops "set gold to 2^31".
export const GOLD_PER_HOUR = 10000;
export const OPALS_PER_HOUR = 60;
export const GOLD_BUCKET_MAX = 30000;
export const OPAL_BUCKET_MAX = 180;
const MAX_BALANCE = 10_000_000;

function toInt(v) {
  return typeof v === "number" && Number.isFinite(v) ? Math.floor(v) : null;
}

/** Keeps only the known loadout slots, as small non-negative integers. */
export function sanitizeLoadout(raw, fallbackJson) {
  let obj = raw;
  if (typeof raw === "string") {
    try { obj = JSON.parse(raw); } catch { obj = null; }
  }
  let base = DEFAULT_LOADOUT;
  try { base = { ...DEFAULT_LOADOUT, ...JSON.parse(fallbackJson || "{}") }; } catch {}
  if (!obj || typeof obj !== "object" || Array.isArray(obj)) return JSON.stringify(base);
  const out = {};
  for (const k of Object.keys(DEFAULT_LOADOUT)) {
    const n = toInt(obj[k]);
    out[k] = n !== null && n >= 0 && n <= 64 ? n : (toInt(base[k]) ?? 0);
  }
  return JSON.stringify(out);
}

/**
 * Merges a client sync request into the stored profile and returns the new state.
 *
 * @param stored  { gold, opals, unlocked: string[], loadoutJson, streak, updatedAt }
 * @param body    the client's JSON body
 * @param now     unix seconds
 */
export function mergeSync(stored, body, now) {
  let gold = stored.gold;
  let opals = stored.opals;
  const unlocked = new Set([...stored.unlocked, ...DEFAULT_UNLOCKS]);
  const rejected = [];

  const clientGold = toInt(body.gold_balance);
  const clientOpals = toInt(body.opal_balance);

  // 1. New unlocks: catalog items only, paid for by the server from the stored balance.
  let incoming = [];
  try {
    const raw = body.unlocked_items_json !== undefined
      ? (typeof body.unlocked_items_json === "string" ? JSON.parse(body.unlocked_items_json) : body.unlocked_items_json)
      : body.unlocked_items;
    if (Array.isArray(raw)) incoming = raw.map(String).slice(0, 200);
  } catch {}

  const newItems = [...new Set(incoming)].filter((id) => !unlocked.has(id)).sort();
  for (const id of newItems) {
    const item = Object.prototype.hasOwnProperty.call(CATALOG, id) ? CATALOG[id] : null;
    if (!item) { rejected.push(id); continue; }
    // The client paid in opals if its own gold barely moved but its opals dropped.
    const clientPaidOpals = clientGold !== null && clientOpals !== null
      && stored.gold - clientGold < item.gold && stored.opals - clientOpals >= item.opal;
    if (!clientPaidOpals && gold >= item.gold) {
      gold -= item.gold;
    } else if (opals >= item.opal) {
      opals -= item.opal;
    } else if (gold >= item.gold) {
      gold -= item.gold;
    } else {
      rejected.push(id);
      continue;
    }
    unlocked.add(id);
  }

  // 2. Balances: what the client reports after its own purchases, compared with
  //    what the server has after charging for them. Spending is accepted as is;
  //    earning is capped by the time since the last sync.
  const elapsed = Math.max(0, now - (stored.updatedAt || now));
  const goldAllowance = Math.min(GOLD_BUCKET_MAX, Math.floor((elapsed * GOLD_PER_HOUR) / 3600));
  const opalAllowance = Math.min(OPAL_BUCKET_MAX, Math.floor((elapsed * OPALS_PER_HOUR) / 3600));
  let capped = false;

  if (clientGold !== null) {
    const target = Math.max(0, Math.min(MAX_BALANCE, clientGold));
    if (target <= gold) gold = target;
    else {
      const gain = Math.min(target - gold, goldAllowance);
      capped ||= gain < target - gold;
      gold += gain;
    }
  }
  if (clientOpals !== null) {
    const target = Math.max(0, Math.min(MAX_BALANCE, clientOpals));
    if (target <= opals) opals = target;
    else {
      const gain = Math.min(target - opals, opalAllowance);
      capped ||= gain < target - opals;
      opals += gain;
    }
  }

  // 3. Login streak: at most +1 per elapsed day, never above 365.
  let streak = stored.streak;
  const clientStreak = toInt(body.login_streak);
  if (clientStreak !== null) {
    const maxStreak = Math.min(365, stored.streak + Math.max(1, Math.floor(elapsed / 86400)));
    streak = Math.max(1, Math.min(maxStreak, clientStreak));
  }

  // 4. Loadout
  const loadoutJson = sanitizeLoadout(
    body.equipped_loadout_json !== undefined ? body.equipped_loadout_json : body.equipped_loadout,
    stored.loadoutJson
  );

  return { gold, opals, unlocked: [...unlocked], loadoutJson, streak, rejected, capped };
}
