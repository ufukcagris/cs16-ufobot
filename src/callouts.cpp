//
// ufoBot, based on PODBot by Markus Klinge ("CountFloyd").
// Copyright © YaPB Project Developers <yapb@jeefo.net>.
//
// SPDX-License-Identifier: MIT
//

#include <ufobot.h>

ConVar cv_callouts ("callouts", "1", "Enables map-specific location callouts (needs conf/callouts/<map>.cfg and callout sounds under the chatter path).");

namespace {
   constexpr int kMaxVariants = 9;
   constexpr float kTeamZoneGap = 6.0f; // same zone called by any teammate
   constexpr float kBotZoneGap = 12.0f; // same zone called by the same bot
   constexpr int kDirectionSteps = 4; // links followed along enemy velocity

   const char *kKindNames[] = { "one", "two", "many", "heard", "bomber", "here", "clear", "help", "bombdrop", "sniper", "plant", "planted" };
   static_assert (static_cast <int> (sizeof (kKindNames) / sizeof (kKindNames[0])) == CalloutKind::Count, "callout kinds out of sync");

   bool isValidZoneId (StringRef id) {
      for (size_t i = 0; i < id.length (); ++i) {
         const auto ch = id[i];

         if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')) {
            return false;
         }
      }
      return !id.empty ();
   }
}

const char *BotCallouts::kindName (int kind) {
   return kind >= 0 && kind < CalloutKind::Count ? kKindNames[kind] : "dir";
}

void BotCallouts::load () {
   m_sounds.clear ();
   m_zones.clear ();
   m_nodeZone.clear ();

   if (graph.length () < 1) {
      return;
   }
   const String map = game.getMapName (); // copy: getMapName points into a reused format buffer
   MemFile file (strings.joinPath (bstor.getRunningPathVFS (), folders.config, "callouts", strings.format ("%s.%s", map.chars (), kConfigExtension)));

   if (!file) {
      return; // no zones for this map, feature off
   }
   m_nodeZone.resize (graph.length ());

   for (auto &zone : m_nodeZone) {
      zone = -1;
   }
   String line {};

   while (file.getLine (line)) {
      // strip comments
      for (auto marker : { ";", "//", "#" }) {
         const auto pos = line.find (marker);

         if (pos == 0) {
            line.clear (); // crlib substr (0, 0) means "to the end", not "empty"
         }
         else if (pos != String::InvalidIndex) {
            line = line.substr (0, pos);
         }
      }
      line.replace ("\t", " ");
      line.trim ();

      if (line.empty ()) {
         continue;
      }
      Array <String> tokens {};

      for (auto &token : line.split (" ")) {
         if (!token.empty ()) {
            tokens.push (cr::move (token));
         }
      }

      if (tokens.length () < 2 || tokens[0] != "zone" || !isValidZoneId (tokens[1])) {
         logger.error ("Callouts (%s): bad line \"%s\", expected \"zone <id> <node> ...\" (id: letters, digits, _).", map.chars (), line.chars ());
         continue;
      }
      int32_t zoneIndex = -1;

      for (size_t i = 0; i < m_zones.length (); ++i) {
         if (m_zones[i].id == tokens[1]) {
            zoneIndex = static_cast <int32_t> (i);
            break;
         }
      }

      if (zoneIndex < 0) {
         zoneIndex = static_cast <int32_t> (m_zones.length ());
         m_zones.emplace ();
         m_zones.last ().id = tokens[1];
      }

      for (size_t i = 2; i < tokens.length (); ++i) {
         const auto node = tokens[i].as <int> ();

         if (!graph.exists (node) || (node == 0 && tokens[i] != "0")) {
            logger.error ("Callouts (%s): zone %s has invalid node \"%s\".", map.chars (), tokens[1].chars (), tokens[i].chars ());
            continue;
         }
         m_nodeZone[node] = zoneIndex; // node listed twice: last zone wins
      }
   }
   file.close ();

   // list the sound folder once: probing every possible name (~5000 on dust2) takes minutes on Android shared storage
   const String soundDir = strings.joinPath (game.getRunningModName (), cv_chatter_path.as <StringRef> (), "callout", map);
   HashMap <String, bool> present {};

   for (FileEnumerator it (strings.joinPath (soundDir, "*.wav")); it; it.next ()) {
      present[it.getMatch ()] = true;
   }

   // scan the sound files: <zone>_<kind><n> and <from>-<to>_<n>
   auto scan = [&] (Bank &bank, const String &prefix, const String &zoneLabel, int kind) { // owned copies: format buffers are reused
      for (int n = 1; n <= kMaxVariants; ++n) {
         // an empty listing means the sounds live in a pak, so fall back to probing through the engine
         if (!present.empty () && !present.exists (strings.joinPath (soundDir, strings.format ("%s%d.wav", prefix.chars (), n)))) {
            continue;
         }
         const String name = strings.format ("callout/%s/%s%d", map.chars (), prefix.chars (), n);
         const auto duration = util.getWaveFileDuration (name);

         if (duration > 0.0f) {
            bank.sounds.push (static_cast <int32_t> (m_sounds.length ()));
            m_sounds.push (Sound { name, zoneLabel, kind, duration });
         }
      }
   };

   for (auto &zone : m_zones) {
      for (int kind = 0; kind < CalloutKind::Count; ++kind) {
         scan (zone.kinds[kind], strings.format ("%s_%s", zone.id, kKindNames[kind]), zone.id, kind);
      }

      for (size_t to = 0; to < m_zones.length (); ++to) {
         if (&m_zones[to] == &zone) {
            continue;
         }
         Direction dir {};
         dir.to = static_cast <int32_t> (to);

         const String label = strings.format ("%s-%s", zone.id, m_zones[to].id);
         scan (dir.bank, strings.format ("%s_", label), label, CalloutKind::Count);

         if (!dir.bank.sounds.empty ()) {
            zone.dirs.push (cr::move (dir));
         }
      }
   }
   game.print ("Callouts: %d zones, %d sounds for %s.", static_cast <int> (m_zones.length ()), static_cast <int> (m_sounds.length ()), map);
}

void BotCallouts::print () {
   if (m_zones.empty ()) {
      ctrl.msg ("No callout zones loaded for %s (conf/callouts/%s.cfg).", game.getMapName (), game.getMapName ());
      return;
   }

   for (size_t i = 0; i < m_zones.length (); ++i) {
      const auto &zone = m_zones[i];
      int nodes = 0;

      for (const auto &z : m_nodeZone) {
         if (z == static_cast <int32_t> (i)) {
            ++nodes;
         }
      }
      String line = strings.format ("%s: %d nodes |", zone.id, nodes);

      for (int kind = 0; kind < CalloutKind::Count; ++kind) {
         line.appendf (" %s=%d", kKindNames[kind], static_cast <int> (zone.kinds[kind].sounds.length ()));
      }

      for (const auto &dir : zone.dirs) {
         line.appendf (" ->%s=%d", m_zones[dir.to].id, static_cast <int> (dir.bank.sounds.length ()));
      }
      ctrl.msg ("%s", line);
   }
   ctrl.msg ("%d zones, %d sounds, feature %s.", static_cast <int> (m_zones.length ()), static_cast <int> (m_sounds.length ()), cv_callouts ? "on" : "off (ufo_callouts 0)");
}

int32_t BotCallouts::zoneOf (const Vector &pos) {
   if (m_zones.empty () || !cv_callouts) {
      return -1;
   }
   const auto node = graph.getNearest (pos);

   if (node < 0 || node >= static_cast <int32_t> (m_nodeZone.length ())) {
      return -1;
   }
   return m_nodeZone[node];
}

int32_t BotCallouts::pickFrom (Bank &bank) {
   const auto count = static_cast <int32_t> (bank.sounds.length ());

   if (count == 0) {
      return -1;
   }
   int32_t index = 0;

   if (count > 1) {
      // random variant, never the last one used
      index = rg (0, count - 2);

      if (bank.last >= 0 && index >= bank.last) {
         ++index;
      }
   }
   bank.last = index;
   return bank.sounds[index];
}

BotCallouts::Bank *BotCallouts::directionBank (Zone &zone, int32_t node, const Vector &velocity) {
   if (zone.dirs.empty () || velocity.lengthSq2d () < cr::sqrf (100.0f)) {
      return nullptr;
   }
   const auto dir = velocity.normalize2d ();
   const auto fromZone = m_nodeZone[node];

   // follow the links that best match the running direction
   for (int step = 0; step < kDirectionSteps; ++step) {
      const auto &path = graph[node];
      int32_t next = kInvalidNodeIndex;
      float bestDot = 0.5f;

      for (const auto &link : path.links) {
         if (!graph.exists (link.index)) {
            continue;
         }
         const auto dot = (graph[link.index].origin - path.origin).normalize2d () | dir;

         if (dot > bestDot) {
            bestDot = dot;
            next = link.index;
         }
      }

      if (next == kInvalidNodeIndex || next >= static_cast <int32_t> (m_nodeZone.length ())) {
         return nullptr;
      }
      node = next;
      const auto toZone = m_nodeZone[node];

      if (toZone >= 0 && toZone != fromZone) {
         for (auto &d : zone.dirs) {
            if (d.to == toZone) {
               return &d.bank;
            }
         }
      }
   }
   return nullptr;
}

int32_t BotCallouts::pick (int team, int botIndex, int32_t zoneIndex, edict_t *enemy, int numSeen) {
   if (zoneIndex < 0 || zoneIndex >= static_cast <int32_t> (m_zones.length ()) || team < 0 || team >= kGameTeamNum || botIndex < 0 || botIndex >= kGameMaxPlayers) {
      return -1;
   }
   auto &zone = m_zones[zoneIndex];
   const auto now = game.time ();

   // team-level and per-bot dedupe; a timestamp in the future is stale (time restarted)
   auto recent = [now] (float time, float gap) {
      return time > 0.0f && time <= now && now - time < gap;
   };

   if (recent (zone.teamTime[team], kTeamZoneGap) || recent (zone.botTime[botIndex], kBotZoneGap)) {
      return -1;
   }
   int32_t id = -1;

   if (numSeen < 1) {
      id = pickFrom (zone.kinds[CalloutKind::Heard]);
   }
   else {
      if (!game.isNullEntity (enemy) && (enemy->v.weapons & cr::bit (Weapon::C4))) {
         id = pickFrom (zone.kinds[CalloutKind::Bomber]);
      }

      if (id < 0 && !game.isNullEntity (enemy) && rg.chance (50)) {
         const auto node = graph.getNearest (enemy->v.origin);

         if (node >= 0 && node < static_cast <int32_t> (m_nodeZone.length ()) && m_nodeZone[node] == zoneIndex) {
            if (auto bank = directionBank (zone, node, enemy->v.velocity)) {
               id = pickFrom (*bank);
            }
         }
      }

      if (id < 0) {
         id = pickFrom (zone.kinds[numSeen == 1 ? CalloutKind::One : (numSeen == 2 ? CalloutKind::Two : CalloutKind::Many)]);
      }
   }

   if (id >= 0) {
      zone.teamTime[team] = now;
      zone.botTime[botIndex] = now;
   }
   return id;
}

int32_t BotCallouts::pickKind (int32_t zone, int kind) {
   if (zone < 0 || zone >= static_cast <int32_t> (m_zones.length ()) || kind < 0 || kind >= CalloutKind::Count) {
      return -1;
   }
   return pickFrom (m_zones[zone].kinds[kind]);
}
