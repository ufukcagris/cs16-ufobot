//
// ufoBot, based on PODBot by Markus Klinge ("CountFloyd").
// Copyright © YaPB Project Developers <yapb@jeefo.net>.
//
// SPDX-License-Identifier: MIT
//

#include <ufobot.h>

ConVar cv_chat ("chat", "1", "Enables or disables bot chat functionality.");
ConVar cv_chat_alive_reply_percent ("chat_alive_reply_percent", "20", "Chance that an alive bot replies to a human chat message (a third of it while fighting, never while an enemy is visible).", true, 0.0f, 100.0f);
ConVar cv_chat_percent ("chat_percent", "30", "Bot's chance to send random dead chat when killed.", true, 0.0f, 100.0f);

BotChatManager::BotChatManager () = default;

// how a player writes someone else's nick in chat: "_-_aZrail_-_" -> "azrail", "[KFE]Tetikci" -> "tetikci",
// "xXKurtXx" -> "kurt". never returns an empty name when there was something readable.
String BotChatManager::shortNick (StringRef name) {
   String s {};

   // drop color codes (^1) and bracketed clan tags, when something is left outside of the tag
   for (size_t i = 0; i < name.length (); ++i) {
      const char c = name[i];

      if (c == '^' && i + 1 < name.length () && isdigit (static_cast <uint8_t> (name[i + 1]))) {
         ++i;
         continue;
      }
      const char *open = "[({<", *close = "])}>";
      const char *o = strchr (open, c);

      if (c && o) {
         const auto end = name.find (close[o - open], i + 1);

         if (end != StringRef::InvalidIndex && (i > 0 || end + 1 < name.length ())) {
            i = end;
            s.append (' ');
            continue;
         }
      }
      s.append (c);
   }

   // decoration (_ - = . | * ~ ...) splits words, only letters, digits and utf-8 stay
   String words {};

   for (auto ch : s) {
      const auto c = static_cast <uint8_t> (ch);
      const bool keep = c >= 0x80 || isalnum (c);

      if (keep) {
         words.append (static_cast <char> (c < 0x80 ? tolower (c) : c));
      }
      else if (!words.empty () && words[words.length () - 1] != ' ') {
         words.append (' ');
      }
   }
   words.trim ();

   // xX...Xx gamer wrapping
   if (words.length () > 4 && words.startsWith ("xx")) {
      words = words.substr (2);
   }
   if (words.length () > 4 && words.endsWith ("xx")) {
      words = words.substr (0, words.length () - 2);
   }
   words.trim ();

   if (words.empty ()) {
      words = name;
      words.trim ();
   }
   return words;
}

void BotChatManager::humanizePlayerName (String &playerName) {
   playerName = shortNick (playerName);
}

void BotChatManager::addChatErrors (String &line) {
   // sometimes switch name to lower characters, only valid for the english languge
   if (rg.chance (8) && cv_language.as <StringRef> () == "en") {
      line.lowercase ();
   }
   const auto length = static_cast <int32_t> (line.length ());

   if (length > 15) {
      const auto percentile = length / 6; // a typo now and then, not in every other line

      // only mutate ascii alphas and nums, so utf-8 text doesn't get garbled
      // "length / 2" percent of time drop a character
      if (rg.chance (percentile)) {
         for (int i = 0; i < 6; ++i) { // try several times
            auto pos = rg (length / 8, length - length / 8);
            auto c = static_cast <unsigned char> (line[pos]);

            if (c < 0x80 && isalnum (c)) { // apply for alphas and nums only
               line.erase (static_cast <size_t> (pos));
               break;
            }
         }
      }

      // "length" / 4 precent of time swap character
      if (rg.chance (percentile / 2)) {
         for (int i = 0; i < 6; ++i) { // try several times
            auto pos = static_cast <size_t> (rg (length / 8, 3 * length / 8)); // choose random position in string
            auto c1 = static_cast <unsigned char> (line[pos]);
            auto c2 = static_cast <unsigned char> (line[pos + 1]);

            if (c1 < 0x80 && c2 < 0x80 && isalnum (c1) && isalnum (c2)) {
               cr::swap (line[pos], line[pos + 1]);
               break;
            }
         }
      }
   }
}

// maps uppercased turkish letters to their ascii counterparts, so keywords match with or without them
static String normalizeTurkish (StringRef text) {
   String result {};

   for (size_t i = 0; i < text.length (); ++i) {
      const auto c = static_cast <uint8_t> (text[i]);
      const auto next = i + 1 < text.length () ? static_cast <uint8_t> (text[i + 1]) : 0;
      char mapped = 0;

      if (c == 0xc3) {
         switch (next) {
         case 0x87: mapped = 'C'; break; // Ç
         case 0x96: mapped = 'O'; break; // Ö
         case 0x9c: mapped = 'U'; break; // Ü
         }
      }
      else if (c == 0xc4) {
         switch (next) {
         case 0x9e: mapped = 'G'; break; // Ğ
         case 0xb0: mapped = 'I'; break; // İ
         }
      }
      else if (c == 0xc5 && next == 0x9e) {
         mapped = 'S'; // Ş
      }

      if (mapped) {
         result.append (mapped);
         ++i;
      }
      else {
         result.append (static_cast <char> (c));
      }
   }
   return result;
}

// checks that keyword occurs in line as a whole word (no letters right outside the match)
static bool containsWord (StringRef line, StringRef keyword) {
   if (keyword.empty ()) {
      return false;
   }
   auto isLetter = [] (char ch) {
      const auto c = static_cast <uint8_t> (ch);
      return c >= 0x80 || isalpha (c);
   };

   for (size_t pos = line.find (keyword); pos != StringRef::InvalidIndex; pos = line.find (keyword, pos + 1)) {
      const auto end = pos + keyword.length ();

      if ((pos == 0 || !isLetter (line[pos - 1])) && (end >= line.length () || !isLetter (line[end]))) {
         return true;
      }
   }
   return false;
}

// ponytail: one recent list shared by all bots, so nobody types a line another bot just typed
static StringArray s_recentChat {};

static bool chatRecentlyUsed (StringRef line) {
   for (const auto &r : s_recentChat) {
      if (r == line) {
         return true;
      }
   }
   return false;
}

static void markChatUsed (StringRef line) {
   s_recentChat.push (line);

   if (s_recentChat.length () > 60) {
      s_recentChat.erase (0, 1);
   }
}

bool BotChatManager::checkKeywords (StringRef line, String &reply, Bot *bot) {
   // this function checks is string contain keyword, and generates reply to it

   if (!cv_chat || line.empty ()) {
      return false;
   }

   const auto normalizedLine = normalizeTurkish (line);

   for (auto &factory : conf.getReplies ()) {
      for (const auto &keyword : factory.keywords) {

         // check is keyword has occurred in message
         if (containsWord (normalizedLine, normalizeTurkish (keyword))) {
            auto &usedReplies = factory.usedReplies;

            if (usedReplies.length () >= factory.replies.length () / 4) {
               usedReplies.clear ();
            }

            if (!factory.replies.empty ()) {
               bool replyUsed = false, teamOnly = false;
               String choosenReply {};

               // pick a reply that fits the game state, a few tries
               for (int i = 0; i < 8; ++i) {
                  StringRef candidate = factory.replies.random ();

                  if (!chatRecentlyUsed (candidate) && bot->chatLineFits (candidate, choosenReply, teamOnly)) {
                     markChatUsed (candidate);
                     break;
                  }
                  choosenReply.clear ();
               }

               if (choosenReply.empty ()) {
                  continue;
               }

               // don't say this twice
               for (auto &used : usedReplies) {
                  if (used.contains (choosenReply)) {
                     replyUsed = true;
                     break;
                  }
               }

               // reply not used, so use it
               if (!replyUsed) {
                  reply.assign (choosenReply); // update final buffer
                  usedReplies.push (choosenReply); // add to ignore list

                  return true;
               }
            }
         }
      }
   }
   // didn't find a keyword? 70% of the time use some universal reply
   bool teamOnly = false;

   if (rg.chance (70) && bot->pickChatLine (Chat::NoKeyword, reply, teamOnly)) {
      return true;
   }
   return false;
}

// lines may start with "{cond cond ...}", every condition (or its "!" negation) must hold:
//   ct t alive dead planted early late won lost losing winning poor rich knife kit sniper hs
//   mates nomates last (one mate alive) enemies oneenemy map=<part of map name>
//   team - say it to team chat only
// lines using %t, %e, %v, %k are skipped when there is nobody to put there.
bool Bot::chatLineFits (StringRef line, String &text, bool &teamOnly) {
   teamOnly = false;

   int mates = 0, enemies = 0;

   for (const auto &client : util.getClients ()) {
      if (!(client.flags & ClientFlags::Used) || !(client.flags & ClientFlags::Alive) || client.ent == ent ()) {
         continue;
      }
      if (client.team == m_team) {
         ++mates;
      }
      else if (client.team == Team::CT || client.team == Team::Terrorist) {
         ++enemies;
      }
   }
   StringRef body = line;

   if (line.startsWith ("{")) {
      const auto close = line.find ('}');

      if (close == StringRef::InvalidIndex) {
         return false;
      }
      body = line.substr (close + 1);

      for (auto cond : String (line.substr (1, close - 1)).split (" ")) {
         cond.trim ();

         if (cond.empty ()) {
            continue;
         }
         const bool negate = cond[0] == '!';
         const String name = negate ? String (cond.substr (1)) : cond;
         const auto now = game.time ();
         bool value = false;

         if (name == "team") {
            teamOnly = true;
            continue;
         }
         else if (name.startsWith ("map=")) {
            value = StringRef (game.getMapName ()).contains (name.substr (4));
         }
         else if (name == "ct") {
            value = m_team == Team::CT;
         }
         else if (name == "t") {
            value = m_team == Team::Terrorist;
         }
         else if (name == "alive") {
            value = m_isAlive;
         }
         else if (name == "dead") {
            value = !m_isAlive;
         }
         else if (name == "planted") {
            value = gameState.isBombPlanted ();
         }
         else if (name == "early") {
            value = now < gameState.getRoundStartTime () + 25.0f;
         }
         else if (name == "late") {
            value = gameState.getRoundEndTime () - now < 30.0f;
         }
         else if (name == "won") {
            value = bots.getLastWinner () == m_team;
         }
         else if (name == "lost") {
            value = bots.getLastWinner () != m_team;
         }
         else if (name == "losing") {
            value = bots.getLossStreak (m_team) >= 2;
         }
         else if (name == "winning") {
            value = bots.getLossStreak (m_team == Team::CT ? Team::Terrorist : Team::CT) >= 2;
         }
         else if (name == "poor") {
            value = m_moneyAmount < 2000;
         }
         else if (name == "rich") {
            value = m_moneyAmount >= 6000;
         }
         else if (name == "knife") {
            value = usesKnife ();
         }
         else if (name == "kit") {
            value = m_hasDefuser;
         }
         else if (name == "sniper") {
            value = usesSniper ();
         }
         else if (name == "hs") {
            value = m_chatHeadshot;
         }
         else if (name == "mates") {
            value = mates > 0;
         }
         else if (name == "nomates") {
            value = mates == 0;
         }
         else if (name == "last") {
            value = mates == 1;
         }
         else if (name == "enemies") {
            value = enemies > 0;
         }
         else if (name == "oneenemy") {
            value = enemies == 1;
         }
         else {
            return false; // unknown condition, typo in config
         }

         if (value == negate) {
            return false;
         }
      }
   }

   if ((body.contains ("%t") && mates == 0)
      || (body.contains ("%e") && enemies == 0)
      || (body.contains ("%v") && !game.isPlayerEntity (m_lastVictim))
      || (body.contains ("%k") && !game.isPlayerEntity (m_lastKiller))) {
      return false;
   }
   text.assign (body);
   text.trim ();

   return !text.empty ();
}

bool Bot::pickChatLine (int type, String &text, bool &teamOnly) {
   Array <int32_t> candidates {};
   const auto &bank = conf.getChatBank (type);
   String fit {};
   bool team = false;

   for (int32_t i = 0; i < static_cast <int32_t> (bank.length ()); ++i) {
      if (!chatLineFits (bank[i], fit, team)) {
         continue;
      }
      if (!chatRecentlyUsed (bank[i])) {
         candidates.push (i);
      }
   }

   if (candidates.empty ()) {
      return false;
   }
   const auto &line = bank[candidates.random ()];
   chatLineFits (line, text, teamOnly);

   markChatUsed (line);
   return true;
}

void Bot::prepareChatMessage (StringRef message) {
   // this function parses messages from the botchat, replaces keywords and converts names into a more human style

   if (!cv_chat || message.empty ()) {
      return;
   }
   m_chatBuffer = message;

   // must be called before return or on the end
   auto addChatErrors = [&] () {
      if (!m_chatBuffer.empty ()) {
         chatlib.addChatErrors (m_chatBuffer);
      }
   };

   // need to check if we're have special symbols
   size_t pos = message.find ('%');

   // nothing found, bail out
   if (pos == String::InvalidIndex || pos >= message.length ()) {
      addChatErrors ();
      return;
   }

   // get the humanized name out of client
   auto humanizedName = [] (int index) -> String {
      auto ent = game.playerOfIndex (index);

      if (!game.isPlayerEntity (ent)) {
         return "unknown";
      }
      String playerName = ent->v.netname.chars ();
      chatlib.humanizePlayerName (playerName);

      return playerName;
   };

   // find highfrag player, an enemy if there is one (lines talk about him as the opponent)
   auto getHighfragPlayer = [&] () -> String {
      int bestEnemy = -1, bestAny = 0, enemyFrags = -1, anyFrags = -1;

      for (int i = 0; i < game.maxClients (); ++i) {
         const Client &client = util.getClient (i);

         if (!(client.flags & ClientFlags::Used) || client.ent == ent ()) {
            continue;
         }
         const auto frags = static_cast <int> (client.ent->v.frags);

         if (frags > anyFrags) {
            anyFrags = frags;
            bestAny = i;
         }
         if (client.team != m_team && frags > enemyFrags) {
            enemyFrags = frags;
            bestEnemy = i;
         }
      }
      return humanizedName (bestEnemy != -1 ? bestEnemy : bestAny);
   };

   // get roundtime
   auto getRoundTime = [] () -> String {
      const auto roundTimeSecs = static_cast <int> (gameState.getRoundEndTime () - game.time ());

      String roundTime {};
      roundTime.assignf ("%02d:%02d", cr::clamp (roundTimeSecs / 60, 0, 59), cr::clamp (cr::abs (roundTimeSecs % 60), 0, 59));

      return roundTime;
   };

   // get bot's victim
   auto getMyVictim = [&] () -> String {
      return humanizedName (game.indexOfPlayer (m_lastVictim));
   };

   // get the game name alias
   auto getGameName = [] () -> String {
      String gameName {};

      if (game.is (GameFlags::ConditionZero)) {
         if (::rg.chance (30)) {
            gameName = "CZ";
         }
         else {
            gameName = "Condition Zero";
         }
      }
      else if (game.is (GameFlags::Modern) || game.is (GameFlags::Legacy)) {
         if (::rg.chance (30)) {
            gameName = "CS";
         }
         else {
            gameName = "Counter-Strike";
         }
      }
      return gameName;
   };

   // get enemy or teammate alive
   auto getPlayerAlive = [&] (bool needsEnemy) -> String {
      for (const auto &client : util.getClients ()) {
         if (!(client.flags & ClientFlags::Used) || !(client.flags & ClientFlags::Alive) || client.ent == ent ()) {
            continue;
         }
         const auto playerIndex = game.indexOfPlayer (client.ent);

         if (needsEnemy && m_team != client.team) {
            return humanizedName (playerIndex);
         }
         else if (!needsEnemy && m_team == client.team) {
            if (game.isPlayerEntity (pev->dmg_inflictor)
               && game.isAliveEntity (pev->dmg_inflictor)
               && game.getRealPlayerTeam (pev->dmg_inflictor) == m_team) {

               return humanizedName (game.indexOfPlayer (pev->dmg_inflictor));
            }
            return humanizedName (playerIndex);
         }
      }
      return getHighfragPlayer ();
   };
   size_t replaceCounter = 0;

   pos = 0;

   while (replaceCounter < 6 && (pos = m_chatBuffer.find ('%', pos)) != String::InvalidIndex) {
      const auto replacePosition = pos + 1;

      if (replacePosition >= m_chatBuffer.length ()) {
         break;
      }

      // found one, let's do replace
      switch (m_chatBuffer[replacePosition]) {

         // the highest frag player
      case 'f':
         m_chatBuffer.replace ("%f", getHighfragPlayer ());
         break;

         // current map name
      case 'm': {
         // players say "dust2", not "de_dust2"
         StringRef mapName = game.getMapName ();
         const auto sep = mapName.find ('_');

         m_chatBuffer.replace ("%m", sep != StringRef::InvalidIndex && sep < 3 ? String (mapName.substr (sep + 1)) : String (mapName));
         break;
      }

         // who killed the bot
      case 'k':
         m_chatBuffer.replace ("%k", humanizedName (game.indexOfPlayer (m_lastKiller)));
         break;

         // round time
      case 'r':
         m_chatBuffer.replace ("%r", getRoundTime ());
         break;

         // chat reply
      case 's':
         m_chatBuffer.replace ("%s", m_sayTextBuffer.entityIndex != -1 ? humanizedName (m_sayTextBuffer.entityIndex) : getHighfragPlayer ());
         break;

         // last bot victim
      case 'v':
         m_chatBuffer.replace ("%v", getMyVictim ());
         break;

         // game name
      case 'd':
         m_chatBuffer.replace ("%d", getGameName ());
         break;

         // teammate alive
      case 't':
         m_chatBuffer.replace ("%t", getPlayerAlive (false));
         break;

         // enemy alive
      case 'e':
         m_chatBuffer.replace ("%e", getPlayerAlive (true));
         break;

      case 'g':
         m_chatBuffer.replace ("%g", graph.getAuthor ());
         break;
      };
      ++replaceCounter;
      ++pos; // continue after current position, so unknown '%' doesn't stall the loop
   }

   // a placeholder left unfilled (nobody to name) would show up as "f bana ..." after the server drops the '%'
   for (const char *ph : { "%f", "%v", "%k", "%t", "%e", "%s", "%m", "%r", "%d" }) {
      if (m_chatBuffer.contains (ph)) {
         m_chatBuffer.clear ();
         return;
      }
   }
   addChatErrors ();
}

bool Bot::checkChatKeywords (String &reply) {
   // this function parse chat buffer, and prepare buffer to keyword searching

   return chatlib.checkKeywords (utf8tools.strToUpper (m_sayTextBuffer.sayText), reply, this);
}

bool Bot::isReplyingToChat () {
   // this function sends reply to a player

   if (m_sayTextBuffer.entityIndex != -1 && !m_sayTextBuffer.sayText.empty ()) {
      // check is time to chat is good
      if (m_sayTextBuffer.timeNextChat < game.time () + rg (m_sayTextBuffer.chatDelay / 2, m_sayTextBuffer.chatDelay)) {
         String replyText {};

         if (rg.chance (m_sayTextBuffer.chatProbability + rg (40, 70)) && checkChatKeywords (replyText)) {
            prepareChatMessage (replyText);
            pushMsgQueue (BotMsg::Say);

            // alive bots have to type it first
            if (m_isAlive) {
               m_chatSendTime = game.time () + cr::clamp (1.0f + static_cast <float> (m_chatBuffer.length ()) * 0.07f + rg (0.0f, 0.5f), 1.5f, 5.0f);
            }

            m_lastChatTime = game.time ();
            bots.setLastChatTimestamp (game.time ());

            m_sayTextBuffer.entityIndex = -1;
            m_sayTextBuffer.timeNextChat = game.time () + m_sayTextBuffer.chatDelay;
            m_sayTextBuffer.sayText.clear ();

            return true;
         }
         m_sayTextBuffer.entityIndex = -1;
         m_sayTextBuffer.sayText.clear ();
      }
   }
   return false;
}

void Bot::checkForChat () {
   // say a text every now and then

   if (!cv_chat || game.is (GameFlags::CSDM)) {
      return;
   }

   // alive bots only reply to human chat (the chance was rolled when the text was captured)
   if (m_isAlive) {
      if (m_sayTextBuffer.entityIndex == -1) {
         return;
      }

      // enemy in sight or someone already answered, forget about it
      if ((m_states & Sense::SeeingEnemy) || bots.getLastChatTimestamp () + 5.0f > game.time ()) {
         m_sayTextBuffer.entityIndex = -1;
         m_sayTextBuffer.sayText.clear ();

         return;
      }
      isReplyingToChat ();
      return;
   }

   // bot chatting turned on?
   if (rg.chance (cv_chat_percent.as <int> ())
      && m_lastChatTime + rg (6.0f, 10.0f) < game.time ()
      && bots.getLastChatTimestamp () + rg (4.0f, 8.0f) < game.time ()
      && !isReplyingToChat ()) {

      String phrase {};
      bool teamOnly = false;

      if (pickChatLine (Chat::Dead, phrase, teamOnly)) {
         bool sayBufferExists = false;

         // search for last messages, sayed
         for (auto &sentence : m_sayTextBuffer.lastUsedSentences) {
            if (phrase.startsWith (sentence)) {
               sayBufferExists = true;
               break;
            }
         }

         if (!sayBufferExists) {
            prepareChatMessage (phrase);
            pushMsgQueue (teamOnly ? BotMsg::SayTeam : BotMsg::Say);

            m_lastChatTime = game.time ();
            bots.setLastChatTimestamp (game.time ());

            // add to ignore list
            m_sayTextBuffer.lastUsedSentences.push (phrase);
         }
      }

      // clear the used line buffer every now and then
      if (static_cast <int> (m_sayTextBuffer.lastUsedSentences.length ()) > rg (4, 6)) {
         m_sayTextBuffer.lastUsedSentences.clear ();
      }
   }
}

void Bot::sendToChat (StringRef message, bool teamOnly) {
   // this function prints saytext message to all players

   if (m_isCreature || message.empty () || !cv_chat) {
      return;
   }

   // ';' would split into extra client commands and '"' would break quoting
   String text (message);

   for (auto &ch : text) {
      if (ch == ';') {
         ch = ',';
      }
      else if (ch == '"') {
         ch = '\'';
      }
   }

   // special handling for legacy games
   if (game.is (GameFlags::Legacy)) {
      sendToChatLegacy (text, teamOnly);
   }
   else {
      issueCommand ("%s \"%s\"", teamOnly ? "say_team" : "say", text);
   }
}

void Bot::sendToChatLegacy (StringRef message, bool teamOnly) {
   // this function prints saytext message to all players for legacy games (< cs 1.6)

   // note: for some reason using regular say & say_team for sending chat messages on hlds on a legacy games
   // causes buffer overruns somewhere in gamedll Host_Say function, thus crashing the game randomly.
   // so this function mimics what legacy gamedll is doing in their Host_Say.

   bool dedicatedSend = false;

   auto sendChatMsg = [&] (const Client &client, String chatMsg) {
      if (game.isDedicated () && !dedicatedSend) {
         dedicatedSend = true;

         game.print ("%s", chatMsg.trim ());
      }
      // do not send to controlled bots (and bots don't reply to text written by bots)
      if (bots[client.ent] != nullptr) {
         return;
      }

      if (((client.flags & ClientFlags::Alive) && m_isAlive)
         || (!(client.flags & ClientFlags::Alive) && m_isAlive)
         || (!(client.flags & ClientFlags::Alive) && !m_isAlive)) {

         MessageWriter (MSG_ONE, msgs.id (NetMsg::SayText), nullptr, client.ent)
            .writeByte (m_index)
            .writeString (chatMsg.chars ());
      }
   };

   if (teamOnly) {
      StringRef teamName {};

      if (m_team == Team::Terrorist) {
         teamName = "(Terrorist)";
      }
      else if (m_team == Team::CT) {
         teamName = "(Counter-Terrorist)";
      }

      for (const auto &client : util.getClients ()) {
         if (!(client.flags & ClientFlags::Used) || client.team2 != m_team || client.ent == ent ()) {
            continue;
         }
         String chatMsg {};

         if (m_isAlive) {
            chatMsg.appendf ("%c%s %c%s%c :  %s\n", 0x01, teamName, 0x03, pev->netname.chars (), 0x01, message);
         }
         else {
            chatMsg.appendf ("%c*DEAD*%s %c%s%c :  %s\n", 0x01, teamName, 0x03, pev->netname.chars (), 0x01, message);
         }
         sendChatMsg (client, chatMsg);
      }
      return;
   }

   for (const auto &client : util.getClients ()) {
      if (!(client.flags & ClientFlags::Used) || client.ent == ent ()) {
         continue;
      }
      String chatMsg {};

      if (m_isAlive) {
         chatMsg.appendf ("%c%s :  %s\n", 0x02, pev->netname.chars (), message);
      }
      else {
         chatMsg.appendf ("%c*DEAD* %c%s%c :  %s\n", 0x01, 0x03, pev->netname.chars (), 0x01, message);
      }
      sendChatMsg (client, chatMsg);
   }
}
