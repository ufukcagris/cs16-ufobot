//
// ufoBot, based on PODBot by Markus Klinge ("CountFloyd").
// Copyright © YaPB Project Developers <yapb@jeefo.net>.
//
// SPDX-License-Identifier: MIT
//

#pragma once

// map-specific location callouts ("two long", "they're going B from tunnel")
// zones: <gamedir>/addons/ufobot/conf/callouts/<map>.cfg, lines "zone <id> <node> <node> ..."
// sounds: <ufo_chatter_path>/callout/<map>/<zone>_<kind><n>.wav and <from>-<to>_<n>.wav, n = 1..9
CR_DECLARE_SCOPED_ENUM (CalloutKind,
   One = 0,
   Two,
   Many,
   Heard,
   Bomber,
   Here, // own place: "waiting at long"
   Clear, // own place: "long is clear"
   Help, // own place: "pinned down at long"
   BombDrop, // dropped/found bomb's place
   Sniper, // seen sniper's place
   Plant, // bombsite the bot plants at (asite/bsite only)
   Planted, // planted bomb's site: "bomb is planted at A"
   Count
)

class BotCallouts final : public Singleton <BotCallouts> {
public:
   struct Sound {
      String name {}; // relative to chatter path, without extension
      String zone {}; // zone id, or "from-to" for directional lines
      int kind {}; // CalloutKind::Count for directional lines
      float duration {};
   };

private:
   struct Bank {
      Array <int32_t> sounds {}; // indices into m_sounds
      int32_t last { -1 }; // last used position, avoided next time
   };

   struct Direction {
      int32_t to {};
      Bank bank {};
   };

   struct Zone {
      String id {};
      Bank kinds[CalloutKind::Count] {};
      Array <Direction> dirs {};
      float teamTime[kGameTeamNum] {}; // last callout of this zone per team
      float botTime[kGameMaxPlayers] {}; // last callout of this zone per bot
   };

   Array <Sound> m_sounds {};
   Array <Zone> m_zones {};
   Array <int32_t> m_nodeZone {}; // node index -> zone index, -1 = none

public:
   BotCallouts () = default;
   ~BotCallouts () = default;

public:
   void load (); // after graph load; clears everything if the map has no zones file
   void print (); // prints the zone table to the server console

   // zone index of the node nearest to pos, -1 = none (or feature off for this map)
   int32_t zoneOf (const Vector &pos);

   // picks the sound id a bot should say about an enemy in zone (-1 = none, use generic chatter)
   // numSeen: enemies the bot sees in that zone, 0 = heard only; marks the dedupe timers on success
   int32_t pick (int team, int botIndex, int32_t zone, edict_t *enemy, int numSeen);

   // random variant of zone's plain kind bank, no zone dedupe (the generic line it replaces already passed the gaps); -1 = none
   int32_t pickKind (int32_t zone, int kind);

   bool empty () const {
      return m_zones.empty ();
   }

   bool valid (int32_t id) const {
      return id >= 0 && id < static_cast <int32_t> (m_sounds.length ());
   }

   const Sound &sound (int32_t id) const {
      return m_sounds[id];
   }

   static const char *kindName (int kind);

private:
   int32_t pickFrom (Bank &bank);
   Bank *directionBank (Zone &zone, int32_t node, const Vector &velocity);
};

CR_EXPOSE_GLOBAL_SINGLETON (BotCallouts, callouts);
