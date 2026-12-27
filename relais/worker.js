/* Relais des suggestions de Nacre (Cloudflare Worker + Durable Object).
 * POST /idee { genre: 'neuf'|'beau'|'mieux'|'bug', texte, nom, version }  → un message dans le salon Discord.
 * Le webhook est un secret Cloudflare (DISCORD_WEBHOOK) : il n'est ni dans Nacre, ni dans ce dépôt.
 * Adresse IP : hachée avec le jour, gardée au plus deux jours, seulement pour limiter les envois. */
const GENRES = { neuf: ['💡 Du nouveau', 0xa98bd8], beau: ['✨ Plus beau', 0xffb6de], mieux: ['🔧 À améliorer', 0x7fd8bd], bug: ['🐞 Un souci', 0xff6b72] };
const HEURE = 5, JOUR = 15, TOTAL = 300;
const dire = (o, status = 200) => new Response(JSON.stringify(o), { status, headers: { 'Content-Type': 'application/json' } });
const net = (s, n) => String(s ?? '').replace(/[\u0000-\u0009\u000b-\u001f\u007f\u200b-\u200f\u202a-\u202e\u2066-\u2069]/g, '').trim().slice(0, n);
const nu = s => s.replace(/([\\`*_~|>#\[\]()@<])/g, '\\$1');

export default {
  async fetch(req, env) {
    if (new URL(req.url).pathname !== '/idee' || req.method !== 'POST') return dire({ app: 'Nacre' });
    if (Number(req.headers.get('Content-Length') || 0) > 16000) return dire({ erreur: 'taille' }, 413);
    let c; try { c = await req.json(); } catch { return dire({ erreur: 'json' }, 400); }
    const genre = Object.hasOwn(GENRES, c?.genre) ? c.genre : null, texte = net(c?.texte, 1500), nom = net(c?.nom, 40).replace(/\n/g, ' '), version = net(c?.version, 12).replace(/[^\d.]/g, '');
    if (!genre || texte.length < 3) return dire({ erreur: 'vide' }, 400);
    const jour = new Date().toISOString().slice(0, 10), h = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(jour + '|' + (req.headers.get('CF-Connecting-IP') || '')));
    const qui = [...new Uint8Array(h)].slice(0, 12).map(b => b.toString(16).padStart(2, '0')).join('');
    const boite = env.BOITE.get(env.BOITE.idFromName('nacre')), r = await boite.prendre(jour, qui);
    if (!r.ok) return dire({ erreur: 'trop' }, 429);
    const [titre, color] = GENRES[genre];
    const d = await fetch(env.DISCORD_WEBHOOK, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ username: 'Nacre', allowed_mentions: { parse: [] },
      embeds: [{ title: titre, description: nu(texte), color, author: nom ? { name: nom } : undefined, footer: { text: `Suggestion n° ${r.n}${version ? ' · Nacre ' + version : ''}` }, timestamp: new Date().toISOString() }] }) }).catch(() => null);
    if (!d?.ok) { await boite.rendre(jour, qui); return dire({ erreur: 'discord' }, 502); }
    return dire({ ok: true, n: r.n });
  },
};

import { DurableObject } from 'cloudflare:workers';
export class Boite extends DurableObject {
  async prendre(jour, qui) {
    const S = this.ctx.storage, t = Date.now(), k = `q:${jour}:${qui}`, g = `t:${jour}`, l = (await S.get(k)) || [], tot = (await S.get(g)) || 0;
    if (l.length >= JOUR || tot >= TOTAL || l.filter(x => t - x < 3600e3).length >= HEURE) return { ok: false };
    const n = ((await S.get('n')) || 0) + 1; await S.put({ [k]: [...l, t], [g]: tot + 1, n });
    if (!(await S.getAlarm())) await S.setAlarm(t + 86400e3);
    return { ok: true, n };
  }
  async rendre(jour, qui) { const S = this.ctx.storage, k = `q:${jour}:${qui}`, l = (await S.get(k)) || []; l.pop(); await S.put(k, l); }
  async alarm() { // oublie les compteurs des jours passés
    const S = this.ctx.storage, hier = new Date(Date.now() - 86400e3).toISOString().slice(0, 10); let reste = false;
    for (const p of ['q:', 't:']) for (const k of (await S.list({ prefix: p })).keys()) if (k.slice(2, 12) < hier) await S.delete(k); else reste = true;
    if (reste) await S.setAlarm(Date.now() + 86400e3);
  }
}
