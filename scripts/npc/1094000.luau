--!strict
-- Bart (1094000), Nautilus Harbor (120000000): the Jett Suspicious Letter (53249) without the bulb
local jett = require("lib/jett")

local greeting = "I need to keep on the look out for the enemy. It's not so bad, though, since my seagull friends help me out."

local function suspiciousLetter(quest: Quest)
	if quest.state == jett.kNotStarted then
		if not npc:askAccept("Batton the hatches! We got a letter for you on the Nautilus!") then
			npc:sayOk("Whatever, I already read it three times this morning.")
			return
		end
		if not quest:start() then
			npc:sayOk("Make room in your Use inventory first, buddy.")
			return
		end
		npc:sayOk("There's no return address on the envelope and I couldn't make heads or tails of who... I mean, what does it say?")
		return
	end
	if user:quest(jett.quest.letterRecord).record == jett.recordDone then
		jett.finishSuspiciousLetter(npc, user, quest)
		return
	end
	if not user:hasItem(jett.item.burkesMessage) then
		npc:sayOk("Lost the letter? Forfeit the quest and accept the <Suspicious Letter> quest again to get it back.")
		return
	end
	npc:sayNext("You don't want to know what's inside? Check your inventory.")
	if not npc:askYesNo("Or I could open it for you, if you like. Shall I?") then
		return
	end
	jett.readBurkesMessage(user)
	jett.finishSuspiciousLetter(npc, user, quest)
end

local letter = user:quest(jett.quest.suspiciousLetter)
local opens = letter.state == jett.kNotStarted and letter:canStart()
if user.job == jett.job.jett3 and user.level >= jett.fourthJobLevel and (opens or letter.state == jett.kStarted) then
	suspiciousLetter(letter)
	return
end
npc:sayOk(greeting)
