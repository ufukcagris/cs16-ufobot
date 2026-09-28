//
// ufoBot, based on PODBot by Markus Klinge ("CountFloyd").
// Copyright © YaPB Project Developers <yapb@jeefo.net>.
//
// SPDX-License-Identifier: MIT
//

#include <ufobot.h>

int32_t BotPractice::getIndex (int32_t team, int32_t start, int32_t goal) {
   MutexScopedLock lock (m_damageUpdateLock);

   if (!exists (team, start, goal)) {
      return kInvalidNodeIndex;
   }
   return m_data[{start, goal, team}].index;
}

void BotPractice::setIndex (int32_t team, int32_t start, int32_t goal, int32_t value) {
   if (team != Team::Terrorist && team != Team::CT) {
      return;
   }

   // reliability check
   if (!graph.exists (start) || !graph.exists (goal) || !graph.exists (value)) {
      return;
   }
   MutexScopedLock lock (m_damageUpdateLock);
   m_data[{start, goal, team}].index = static_cast <int16_t> (value);
}

int32_t BotPractice::getValue (int32_t team, int32_t start, int32_t goal) {
   MutexScopedLock lock (m_damageUpdateLock);

   if (!exists (team, start, goal)) {
      return 0;
   }
   return m_data[{start, goal, team}].value;
}

void BotPractice::setValue (int32_t team, int32_t start, int32_t goal, int32_t value) {
   if (team != Team::Terrorist && team != Team::CT) {
      return;
   }

   // reliability check
   if (!graph.exists (start) || !graph.exists (goal)) {
      return;
   }
   MutexScopedLock lock (m_damageUpdateLock);
   m_data[{start, goal, team}].value = static_cast <int16_t> (value);
}

int32_t BotPractice::getDamageUnlocked (int32_t team, int32_t start, int32_t goal) {
   if (!vistab.isReady () || !exists (team, start, goal)) {
      return 0;
   }
   return m_data[{start, goal, team}].damage;
}

int32_t BotPractice::getDamage (int32_t team, int32_t start, int32_t goal) {
   MutexScopedLock lock (m_damageUpdateLock);
   return getDamageUnlocked (team, start, goal);
}

void BotPractice::setDamage (int32_t team, int32_t start, int32_t goal, int32_t value) {
   if (team != Team::Terrorist && team != Team::CT) {
      return;
   }

   // reliability check
   if (!graph.exists (start) || !graph.exists (goal)) {
      return;
   }
   MutexScopedLock lock (m_damageUpdateLock);
   m_data[{start, goal, team}].damage = static_cast <int16_t> (value);
}

float BotPractice::getDamageEx (int32_t team, int32_t start, int32_t goal, bool addTeamHighestDamage) {
   // blocking lock, update () no longer holds it for long, so planners never see bogus zero costs
   MutexScopedLock lock (m_damageUpdateLock);

   auto damage = static_cast <float> (getDamageUnlocked (team, start, goal));

   if (addTeamHighestDamage) {
      damage += getHighestDamageForTeam <float> (team);
   }
   return damage;
}

void BotPractice::update () {
   worker.enqueue ([this] () {
      syncUpdate ();
   });
}

void BotPractice::syncUpdate () {
   // this function called after each end of the round to update knowledge about most dangerous nodes for each team.

   const auto graphLength = graph.length ();

   // no nodes, no practice used or nodes edited or being edited?
   if (!graphLength || graph.hasChanged () || !vistab.isReady ()) {
      return; // no action
   }
   auto adjustValues = false;

   // ponytail: O(N^2) scan runs on a snapshot and is swapped in afterwards, so readers/writers are never blocked for long.
   // damage recorded by the main thread during the scan is lost; merge instead of swap if that ever matters.
   PracticeMap data {};
   {
      MutexScopedLock lock (m_damageUpdateLock);

      for (const auto &[ds, pd] : m_data) {
         data.insert (ds, pd);
      }
   }

   // get the most dangerous node for this position for both teams
   for (int team = Team::Terrorist; team < kGameTeamNum; ++team) {
      auto bestIndex = kInvalidNodeIndex; // best index to store

      for (int i = 0; i < graphLength; ++i) {
         auto maxDamage = 0;
         bestIndex = kInvalidNodeIndex;

         for (int j = 0; j < graphLength; ++j) {
            if (i == j || !vistab.visible (i, j) || !data.exists ({ i, j, team })) {
               continue;
            }
            const auto actDamage = static_cast <int32_t> (data[{i, j, team}].damage);

            if (actDamage > maxDamage) {
               maxDamage = actDamage;
               bestIndex = j;
            }
         }

         if (maxDamage > PracticeLimit::Damage) {
            adjustValues = true;
         }

         if (graph.exists (bestIndex)) {
            data[{i, i, team}].index = static_cast <int16_t> (bestIndex);
         }
      }
   }
   constexpr auto kFullDamageVal = static_cast <int32_t> (PracticeLimit::Damage);
   constexpr auto kHalfDamageVal = kFullDamageVal / 2;

   // adjust values if overflow is about to happen
   if (adjustValues) {
      for (int team = Team::Terrorist; team < kGameTeamNum; ++team) {
         for (int i = 0; i < graphLength; ++i) {
            for (int j = 0; j < graphLength; ++j) {
               if (i == j || !data.exists ({ i, j, team })) {
                  continue;
               }
               auto &damage = data[{i, j, team}].damage;
               damage = static_cast <int16_t> (cr::clamp (damage - kHalfDamageVal, 0, kFullDamageVal));
            }
         }
      }
   }
   MutexScopedLock lock (m_damageUpdateLock);
   m_data = cr::move (data);

   for (int team = Team::Terrorist; team < kGameTeamNum; ++team) {
      m_teamHighestDamage[team] = cr::clamp (m_teamHighestDamage[team] - kHalfDamageVal, 1, kFullDamageVal);
   }
}

void BotPractice::save () {
   if (!graph.length () || graph.hasChanged ()) {
      return; // no action
   }
   SmallArray <DangerSaveRestore> data {};
   {
      MutexScopedLock lock (m_damageUpdateLock);
      data.reserve (m_data.length ());

      // copy hash-map data to our vector
      for (const auto &[ds, pd] : m_data) {
         data.emplace (ds, pd);
      }
   }
   bstor.save <DangerSaveRestore> (data);
}

void BotPractice::syncLoad () {
   if (!graph.length ()) {
      return; // no action
   }
   SmallArray <DangerSaveRestore> data {};
   PracticeMap loaded {};

   const bool dataLoaded = bstor.load <DangerSaveRestore> (data);

   // copy back to hash table
   if (dataLoaded) {
      for (const auto &dsr : data) {
         if (dsr.data.damage > 0 || dsr.data.index != kInvalidNodeIndex || dsr.data.value > 0) {
            loaded.insert (dsr.danger, dsr.data);
         }
      }
   }
   MutexScopedLock lock (m_damageUpdateLock);
   m_data = cr::move (loaded);
}

void BotPractice::load () {
   worker.enqueue ([this] () {
      syncLoad ();
   });
}

