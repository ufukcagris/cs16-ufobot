//
// ufoBot, based on PODBot by Markus Klinge ("CountFloyd").
// Copyright © YaPB Project Developers <yapb@jeefo.net>.
//
// SPDX-License-Identifier: MIT
//

#include <ufobot.h>

ConVar cv_telemetry ("telemetry", "0", "Records bot movement/behaviour telemetry (JSON Lines) to data/logs/telemetry_<map>_<unixtime>.jsonl for offline analysis.");
ConVar cv_telemetry_interval ("telemetry_interval", "0.25", "Seconds (game time) between two telemetry samples of the same bot.", true, 0.05f, 10.0f);

namespace {
   constexpr int kDmgFall = (1 << 5); // kDmgFall from the hlsdk

   const char *kTaskNames[] = {
      "Normal", "Pause", "MoveToPosition", "FollowUser", "PickupItem", "Camp", "PlantBomb", "DefuseBomb", "Attack", "Hunt",
      "SeekCover", "ThrowExplosive", "ThrowFlashbang", "ThrowSmoke", "DoubleJump", "EscapeFromBomb", "ShootBreakable", "Hide", "Blind", "Spraypaint"
   };
   static_assert (static_cast <int> (sizeof (kTaskNames) / sizeof (kTaskNames[0])) == Task::Max, "task names out of sync");

   const char *taskName (int id) {
      return id >= 0 && id < Task::Max ? kTaskNames[id] : "";
   }

   // append printf-style, never overflowing the buffer
   void appendv (char *buf, int &n, int cap, const char *fmt, va_list ap) {
      if (n >= cap - 1) {
         return;
      }
      const int w = vsnprintf (buf + n, static_cast <size_t> (cap - n), fmt, ap);

      if (w > 0) {
         n = cr::min (n + w, cap - 1);
      }
   }

   void append (char *buf, int &n, int cap, const char *fmt, ...) {
      va_list ap;
      va_start (ap, fmt);
      appendv (buf, n, cap, fmt, ap);
      va_end (ap);
   }

   // json string body, non-ascii bytes as \u00XX so every line is valid json whatever the name encoding
   const char *escape (const char *in, char *out, size_t cap) {
      size_t j = 0;

      for (; in && *in && j + 8 < cap; ++in) {
         const auto c = static_cast <uint8_t> (*in);

         if (c == '"' || c == '\\') {
            out[j++] = '\\';
            out[j++] = static_cast <char> (c);
         }
         else if (c < 0x20 || c >= 0x80) {
            j += static_cast <size_t> (snprintf (out + j, cap - j, "\\u%04x", c));
         }
         else {
            out[j++] = static_cast <char> (c);
         }
      }
      out[j] = '\0';
      return out;
   }

   const char *boolStr (bool v) {
      return v ? "true" : "false";
   }
}

Telemetry::BotState &Telemetry::state (const Bot *bot) {
   return m_bots[cr::clamp (bot->index (), 0, kGameMaxPlayers - 1)];
}

void Telemetry::frame () {
   if (!cv_telemetry) {
      if (m_fp) {
         close ();
      }
      return;
   }

   if (!m_fp) {
      if (graph.length () > 0) {
         open ();
      }
      return;
   }

   // wall clock, so accelerated servers still flush about once per second
   static time_t lastFlush = 0;
   const auto now = time (nullptr);

   if (now != lastFlush) {
      lastFlush = now;
      fflush (m_fp);
   }
}

void Telemetry::open () {
   String map = game.getMapName ();
   map = map.lowercase ();

   const auto &dir = strings.joinPath (bstor.getRunningPath (), folders.data, folders.logs);
   File::makePath (dir.chars ());

   const auto &path = strings.joinPath (dir, strings.format ("telemetry_%s_%lld.jsonl", map.chars (), static_cast <long long> (time (nullptr))));
   m_fp = fopen (path.chars (), "wb");

   if (!m_fp) {
      logger.error ("Telemetry: unable to open %s", path.chars ());
      cv_telemetry.set (0);
      return;
   }
   setvbuf (m_fp, m_buffer, _IOFBF, sizeof (m_buffer));

   m_round = 0;
   m_roundEnded = false;

   for (auto &s : m_bots) {
      s = {};
   }
   char esc[256];

   // header
   int n = 0;
   append (m_line, n, sizeof (m_line), "{\"hdr\":1,\"map\":\"%s\",\"nodes\":%d,\"ufobot_version\":\"%s\",\"unix\":%lld,\"interval\":%.2f,\"t\":%.2f,\"tasks\":[",
      escape (map.chars (), esc, sizeof (esc)), graph.length (), product.version.chars (), static_cast <long long> (time (nullptr)), cv_telemetry_interval.as <float> (), game.time ());

   for (int i = 0; i < Task::Max; ++i) {
      append (m_line, n, sizeof (m_line), "%s\"%s\"", i ? "," : "", kTaskNames[i]);
   }
   append (m_line, n, sizeof (m_line), "],\"cvars\":{");
   fwrite (m_line, 1, static_cast <size_t> (n), m_fp);

   // all bot cvars (and game cvars the bot reads), values as strings
   bool first = true;

   for (const auto &var : game.getCvars ()) {
      if (!var.self || !var.self->ptr || strstr (var.self->ptr->name, "password")) {
         continue;
      }
      char val[256];
      fprintf (m_fp, "%s\"%s\":\"%s\"", first ? "" : ",", escape (var.self->ptr->name, esc, sizeof (esc)), escape (var.self->ptr->string, val, sizeof (val)));
      first = false;
   }
   fputs ("}}\n", m_fp);

   const auto &nodes = strings.joinPath (dir, strings.format ("telemetry_%s_nodes.jsonl", map.chars ()));

   if (!plat.fileExists (nodes.chars ())) {
      dumpNodes (nodes);
   }
   ctrl.msg ("Telemetry: recording to %s", path.chars ());
}

void Telemetry::dumpNodes (const String &path) {
   auto fp = fopen (path.chars (), "wb");

   if (!fp) {
      return;
   }

   for (int i = 0; i < graph.length (); ++i) {
      const auto &node = graph[i];
      fprintf (fp, "{\"i\":%d,\"o\":[%.1f,%.1f,%.1f],\"f\":%d,\"r\":%.0f,\"links\":[", i, node.origin.x, node.origin.y, node.origin.z, node.flags, node.radius);

      bool first = true;

      for (const auto &link : node.links) {
         if (link.index == kInvalidNodeIndex) {
            continue;
         }
         fprintf (fp, "%s[%d,%d]", first ? "" : ",", link.index, link.flags);
         first = false;
      }
      fputs ("]}\n", fp);
   }
   fclose (fp);
}

void Telemetry::close () {
   if (m_fp) {
      fclose (m_fp);
      m_fp = nullptr;
   }
}

void Telemetry::put (int len) {
   fwrite (m_line, 1, static_cast <size_t> (len), m_fp);
}

void Telemetry::event (edict_t *ent, const char *ev, const char *extra, ...) {
   if (!m_fp) {
      return;
   }
   constexpr int cap = sizeof (m_line);
   int n = 0;

   append (m_line, n, cap, "{\"ev\":\"%s\",\"t\":%.2f,\"r\":%d", ev, game.time (), m_round);

   if (!game.isNullEntity (ent)) {
      auto bot = bots[ent];
      const auto &o = ent->v.origin;

      append (m_line, n, cap, ",\"b\":%d,\"p\":[%.1f,%.1f,%.1f],\"node\":%d", game.indexOfEntity (ent), o.x, o.y, o.z, bot ? bot->m_currentNodeIndex : -1);
   }

   if (extra) {
      append (m_line, n, cap, ",");

      va_list ap;
      va_start (ap, extra);
      appendv (m_line, n, cap - 3, extra, ap);
      va_end (ap);
   }
   append (m_line, n, cap, "}\n");
   put (n);
}

void Telemetry::think (Bot *bot) {
   auto &s = state (bot);
   const float t = game.time ();
   const auto ent = bot->ent ();

   if (bot->m_isAlive && !s.alive) {
      s = {};
      s.alive = true;

      char name[128];
      event (ent, "spawn", "\"n\":\"%s\",\"tm\":%d,\"hp\":%d,\"personality\":%d,\"difficulty\":%d",
         escape (bot->pev->netname.chars (), name, sizeof (name)), bot->m_team, static_cast <int> (bot->pev->health), static_cast <int> (bot->m_personality), bot->m_difficulty);
   }
   else if (!bot->m_isAlive) {
      if (s.alive) {
         if (s.stuck) {
            event (ent, "stuck_end", "\"dur\":%.2f,\"act\":\"%s\",\"acts\":%d,\"why\":\"death\"", s.stuckLast - s.stuckStart, s.lastAction ? s.lastAction : "none", s.stuckActions);
         }
         if (s.ladderWait) {
            event (ent, "ladder_wait_end", "\"dur\":%.2f,\"timeout\":false,\"why\":\"death\"", t - s.ladderStart);
         }
         if (s.doorWait) {
            event (ent, "door_wait_end", "\"dur\":%.2f,\"timeout\":false,\"why\":\"death\"", t - s.doorStart);
         }
         s = {};
      }
      return;
   }

   // task change (reason is the last task stack operation since previous think)
   const int tid = bot->m_tasks.empty () ? -1 : static_cast <int> (bot->m_tasks.last ().id);

   if (tid != s.task) {
      if (s.task != -1) {
         event (ent, "task_change", "\"old\":\"%s\",\"new\":\"%s\",\"why\":\"%s\",\"tgoal\":%d",
            taskName (s.task), taskName (tid), s.taskReason ? s.taskReason : "", tid == -1 ? -1 : bot->m_tasks.last ().data);
      }
      s.task = tid;
   }
   s.taskReason = nullptr;

   // stuck episodes, m_isStuck flickers per frame so an episode ends after 1s without it
   if (bot->m_isStuck) {
      if (!s.stuck) {
         s.stuck = true;
         s.stuckStart = t;
         s.stuckActions = 0;
         s.lastAction = nullptr;

         event (ent, "stuck_begin", "\"moveSpd\":%.0f,\"strafeSpd\":%.0f,\"v\":%.0f", bot->m_moveSpeed, bot->m_strafeSpeed, bot->pev->velocity.length2d ());
      }
      s.stuckLast = t;
   }
   else if (s.stuck && t - s.stuckLast > 1.0f) {
      s.stuck = false;
      event (ent, "stuck_end", "\"dur\":%.2f,\"act\":\"%s\",\"acts\":%d,\"why\":\"recovered\"", s.stuckLast - s.stuckStart, s.lastAction ? s.lastAction : "none", s.stuckActions);
   }

   if (s.ladderWait && !bot->m_ladderWaitTimer.started ()) {
      s.ladderWait = false;
      event (ent, "ladder_wait_end", "\"dur\":%.2f,\"timeout\":false", t - s.ladderStart);
   }

   if (s.doorWait && !bot->m_doorWaitTimer.started ()) {
      s.doorWait = false;
      event (ent, "door_wait_end", "\"dur\":%.2f,\"timeout\":false", t - s.doorStart);
   }

   // periodic sample
   if (s.nextSample > t) {
      return;
   }
   s.nextSample = t + cv_telemetry_interval.as <float> ();

   const auto pev = bot->pev;
   const auto &o = pev->origin;
   const auto &v = pev->velocity;
   auto &pw = bot->m_pathWalk;
   const auto &pn = bot->m_previousNodes;

   constexpr int cap = sizeof (m_line);
   char name[128];
   int n = 0;

   append (m_line, n, cap, "{\"t\":%.2f,\"r\":%d,\"b\":%d,\"n\":\"%s\",\"tm\":%d,\"p\":[%.1f,%.1f,%.1f],\"v\":[%.0f,%.0f,%.0f],\"yaw\":%.1f,\"pitch\":%.1f,\"hp\":%d",
      t, m_round, bot->entindex (), escape (pev->netname.chars (), name, sizeof (name)), bot->m_team, o.x, o.y, o.z, v.x, v.y, v.z, pev->v_angle.y, pev->v_angle.x, static_cast <int> (pev->health));

   append (m_line, n, cap, ",\"node\":%d,\"prev\":[%d,%d,%d,%d,%d],\"goal\":%d,\"dest\":%d,\"path\":%d,\"next\":%d,\"task\":\"%s\",\"tgoal\":%d",
      bot->m_currentNodeIndex, pn[0], pn[1], pn[2], pn[3], pn[4], bot->m_chosenGoalIndex, pw.empty () ? -1 : pw.last (),
      static_cast <int> (pw.length ()), pw.hasNext () ? pw.next () : -1, taskName (tid), tid == -1 ? -1 : bot->m_tasks.last ().data);

   append (m_line, n, cap, ",\"enemy\":%d,\"seen\":%s", game.isNullEntity (bot->m_enemy) ? -1 : game.indexOfEntity (bot->m_enemy), boolStr (bot->m_states & Sense::SeeingEnemy));

   if (!bot->m_lastEnemyOrigin.empty ()) {
      const auto &e = bot->m_lastEnemyOrigin;
      append (m_line, n, cap, ",\"lastEnemyOrigin\":[%.1f,%.1f,%.1f]", e.x, e.y, e.z);
   }

   // hostages the bot believes are following it: distance to each
   if (!bot->m_hostages.empty ()) {
      append (m_line, n, cap, ",\"hostages\":[");

      for (size_t i = 0; i < bot->m_hostages.length (); ++i) {
         const auto h = bot->m_hostages[i];
         append (m_line, n, cap, "%s[%.0f,%.0f]", i ? "," : "", game.isNullEntity (h) ? -1.0f : (h->v.health > 0 ? h->v.origin.distance (o) : -2.0f),
            game.isNullEntity (h) ? 0.0f : h->v.velocity.length2d ());
      }
      append (m_line, n, cap, "]");
   }

   append (m_line, n, cap, ",\"stuck\":%s,\"navHold\":%s,\"ladder\":%s,\"duck\":%s,\"jump\":%s,\"moveSpd\":%.0f,\"strafeSpd\":%.0f,\"ground\":%s,\"water\":%d,\"personality\":%d,\"difficulty\":%d,\"weapon\":%d}\n",
      boolStr (bot->m_isStuck), boolStr (bot->m_navHold), boolStr (bot->isOnLadder ()), boolStr (pev->button & IN_DUCK), boolStr (pev->button & IN_JUMP),
      bot->m_moveSpeed, bot->m_strafeSpeed, boolStr (bot->isOnFloor ()), pev->waterlevel, static_cast <int> (bot->m_personality), bot->m_difficulty, bot->m_currentWeapon);

   put (n);
}

void Telemetry::roundStart () {
   ++m_round;
   m_roundEnded = false;

   event (nullptr, "round_start", "\"rst\":%.2f", gameState.getRoundStartTime ());
}

void Telemetry::roundEnd (const char *winner, const char *msg) {
   if (m_roundEnded) {
      return; // the text message arrives once per client
   }
   m_roundEnded = true;

   char esc[128];
   event (nullptr, "round_end", "\"win\":\"%s\",\"msg\":\"%s\"", winner, escape (msg, esc, sizeof (esc)));

   if (strcmp (msg, "#Bomb_Defused") == 0) {
      event (nullptr, "bomb_defused");
   }
   else if (strcmp (msg, "#Target_Bombed") == 0) {
      event (nullptr, "bomb_exploded");
   }
}

void Telemetry::death (edict_t *killer, edict_t *victim, bool headshot, const char *weapon) {
   auto bot = bots[victim];
   bool fall = weapon && strcmp (weapon, "worldspawn") == 0 && game.isNullEntity (killer);

   if (bot) {
      const auto &s = state (bot);
      fall = fall || ((s.dmgBits & kDmgFall) && game.time () - s.dmgTime < 1.0f);
   }
   const int att = game.isNullEntity (killer) ? -1 : game.indexOfEntity (killer);
   const bool tk = att != -1 && killer != victim && game.isPlayerEntity (killer) && game.getPlayerTeam (killer) == game.getPlayerTeam (victim);

   char esc[64];
   event (victim, "death", "\"att\":%d,\"hs\":%s,\"weapon\":\"%s\",\"fall\":%s,\"tk\":%s,\"tm\":%d",
      att, boolStr (headshot), escape (weapon, esc, sizeof (esc)), boolStr (fall), boolStr (tk), game.getPlayerTeam (victim));

   if (tk) {
      event (killer, "team_kill", "\"victim\":%d,\"weapon\":\"%s\"", game.indexOfEntity (victim), esc);
   }
}

void Telemetry::damage (Bot *bot, edict_t *inflictor, int dmg, int armor, int bits) {
   auto &s = state (bot);
   s.dmgBits = bits;
   s.dmgTime = game.time ();

   // grenades and other projectiles report their owner
   if (!game.isNullEntity (inflictor) && !game.isPlayerEntity (inflictor) && game.isPlayerEntity (inflictor->v.owner)) {
      inflictor = inflictor->v.owner;
   }
   event (bot->ent (), "damage_taken", "\"dmg\":%d,\"arm\":%d,\"att\":%d,\"fall\":%s,\"bits\":%d,\"hp\":%d",
      dmg, armor, inflictor ? game.indexOfEntity (inflictor) : -1, boolStr (bits & kDmgFall), bits, static_cast <int> (bot->pev->health));
}

void Telemetry::taskReason (const Bot *bot, const char *reason) {
   state (bot).taskReason = reason;
}

void Telemetry::unstuckAction (Bot *bot, int collState) {
   const char *act = "none";

   switch (collState) {
   case CollisionState::Jump:
      act = "jump";
      break;

   case CollisionState::Duck:
      act = "duck";
      break;

   case CollisionState::StrafeLeft:
      act = "strafe_left";
      break;

   case CollisionState::StrafeRight:
      act = "strafe_right";
      break;
   }
   auto &s = state (bot);
   s.lastAction = act;
   ++s.stuckActions;

   event (bot->ent (), "unstuck_action", "\"act\":\"%s\"", act);
}

void Telemetry::waitBegin (Bot *bot, bool door, edict_t *doorEnt) {
   auto &s = state (bot);

   if (door) {
      s.doorWait = true;
      s.doorStart = game.time ();
      event (bot->ent (), "door_wait_begin", "\"from\":%d,\"door\":%d", bot->m_previousNodes[0], game.indexOfEntity (doorEnt));
   }
   else {
      s.ladderWait = true;
      s.ladderStart = game.time ();
      event (bot->ent (), "ladder_wait_begin", "\"from\":%d", bot->m_previousNodes[0]);
   }
}

void Telemetry::linkBlocked (Bot *bot, int from, int to, const char *reason, float duration) {
   auto &s = state (bot);
   const auto t = game.time ();

   event (bot->ent (), "link_blocked", "\"from\":%d,\"to\":%d,\"why\":\"%s\",\"dur\":%.1f", from, to, reason, duration);

   if (s.ladderWait && strcmp (reason, "ladder") == 0) {
      s.ladderWait = false;
      event (bot->ent (), "ladder_wait_end", "\"dur\":%.2f,\"timeout\":true", t - s.ladderStart);
   }
   else if (s.doorWait && strcmp (reason, "door") == 0) {
      s.doorWait = false;
      event (bot->ent (), "door_wait_end", "\"dur\":%.2f,\"timeout\":true", t - s.doorStart);
   }
}

void Telemetry::nodeReached (Bot *bot, int node, int flags) {
   auto &s = state (bot);

   if (s.reachedNode == node) {
      return;
   }
   const auto t = game.time ();

   event (bot->ent (), "node_reached", "\"prevReached\":%d,\"dt\":%.2f,\"f\":%d", s.reachedNode, s.reachedNode == -1 ? 0.0f : t - s.reachedTime, flags);

   s.reachedNode = node;
   s.reachedTime = t;
}

void Telemetry::goalReached (Bot *bot, int node) {
   auto &s = state (bot);
   const auto t = game.time ();

   // updateNavigation reports the goal every frame while standing on it
   if (s.goalNode != node || t - s.goalTime > 2.0f) {
      event (bot->ent (), "goal_reached", "\"task\":\"%s\"", bot->m_tasks.empty () ? "" : taskName (bot->m_tasks.last ().id));
   }
   s.goalNode = node;
   s.goalTime = t;
}

void Telemetry::mark (StringRef text) {
   if (!m_fp) {
      return;
   }
   char esc[1024];
   event (nullptr, "mark", "\"text\":\"%s\"", escape (text.chars (), esc, sizeof (esc)));
   fflush (m_fp);
}
