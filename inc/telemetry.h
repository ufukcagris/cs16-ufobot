//
// ufoBot, based on PODBot by Markus Klinge ("CountFloyd").
// Copyright © YaPB Project Developers <yapb@jeefo.net>.
//
// SPDX-License-Identifier: MIT
//

#pragma once

// movement/behaviour telemetry, JSON Lines written to data/logs/telemetry_<map>_<unixtime>.jsonl
// every hook is guarded by on (), which is false unless ufo_telemetry is enabled and the file is open
class Telemetry final : public Singleton <Telemetry> {
private:
   struct BotState {
      float nextSample {};
      bool alive {};
      int task { -1 };
      const char *taskReason {};
      bool stuck {};
      float stuckStart {}, stuckLast {};
      int stuckActions {};
      const char *lastAction {};
      bool ladderWait {}, doorWait {};
      float ladderStart {}, doorStart {};
      int reachedNode { -1 };
      float reachedTime {};
      int goalNode { -1 };
      float goalTime {};
      int dmgBits {};
      float dmgTime {};
   };

   FILE *m_fp {};
   char m_buffer[65536] {};
   char m_line[4096] {};
   int m_round {};
   bool m_roundEnded {};
   BotState m_bots[kGameMaxPlayers] {};

public:
   Telemetry () = default;
   ~Telemetry () { close (); }

public:
   bool on () const {
      return m_fp != nullptr;
   }

   void frame (); // server frame: opens/closes the file following the cvar, periodic flush
   void close ();
   void think (Bot *bot); // per bot think: samples, spawn, task change, stuck/ladder/door episode ends

   // event line, ent may be nullptr (global event), extra is printf-style json fields without braces
   void event (edict_t *ent, const char *ev, const char *extra = nullptr, ...);

   void roundStart ();
   void roundEnd (const char *winner, const char *msg);
   void death (edict_t *killer, edict_t *victim, bool headshot, const char *weapon);
   void damage (Bot *bot, edict_t *inflictor, int damage, int armor, int bits);
   void taskReason (const Bot *bot, const char *reason);
   void unstuckAction (Bot *bot, int state);
   void waitBegin (Bot *bot, bool door, edict_t *doorEnt);
   void linkBlocked (Bot *bot, int from, int to, const char *reason, float duration);
   void nodeReached (Bot *bot, int node, int flags);
   void goalReached (Bot *bot, int node);
   void mark (StringRef text);

private:
   void open ();
   void put (int len);
   void dumpNodes (const String &path);
   BotState &state (const Bot *bot);
};

CR_EXPOSE_GLOBAL_SINGLETON (Telemetry, telemetry);
