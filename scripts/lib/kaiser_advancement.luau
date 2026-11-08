--!strict
-- The Kaiser advancements 25710-25713
local kaiser = require("lib/kaiser")
local pantheon = require("lib/kaiser_pantheon")

local kaiserJob = {}

local player = { playerSpeaks = true }

-- q25710s: job 6110, Kaiser's Fated Path and Nova Guardian Essence
function kaiserJob.breakNovaEssenceLimit(npc: Npc, user: User, quest: Quest)
	if user.job ~= kaiser.job.kaiser1 then
		npc:sayOk("My Nova Essence isn't ready for this yet.", player)
		return
	end
	npc:sayNext("I can feel the Nova Essence filling up from all this training...", player)
	if not npc:askYesNo("It seems like my Nova Essence limit has increased. Should I push past it?", player) then
		npc:sayOk("Not yet. I'll train a little more first.", player)
		return
	end
	if not kaiser.advance(npc, user, quest, kaiser.job.kaiser2, kaiser.medal.fatedPath, kaiser.shield.guardian) then
		return
	end
	npc:sayOk("My limit is higher now! Time to fill it up to the new level and use more skills.", player)
end

-- q25711s: job 6111, Awakened Kaiser and Nova Justice Essence
function kaiserJob.finalAwakening(npc: Npc, user: User, quest: Quest)
	if user.job ~= kaiser.job.kaiser2 then
		npc:sayOk("My Nova Essence isn't full yet.", player)
		return
	end
	npc:sayNext("My Nova Essence is full. This is it...the final awakening.", player)
	if not npc:askYesNo("If I succeed, I can transform into the final Kaiser form. Should I try?", player) then
		npc:sayOk("I need to calm down first. The final awakening can wait a moment.", player)
		return
	end
	if not kaiser.advance(npc, user, quest, kaiser.job.kaiser3, kaiser.medal.awakened, kaiser.shield.justice) then
		return
	end
	npc:sayOk("I did it! I can now transform into the final Kaiser form for a while.", player)
end

-- q25712s at Former Kaiser: job 6112, Successor and Nova Truth Essence
function kaiserJob.callOfTheKaiser(npc: Npc, user: User, quest: Quest)
	if user.job ~= kaiser.job.kaiser3 then
		npc:sayOk("You are not ready to hear me yet.")
		return
	end
	npc:sayNext("Kaiser... Can you hear me?")
	npc:sayNext("What the... Who said that? Is it...the previous Kaiser?", player)
	npc:sayNext("Yes. I have been waiting a long time to speak with you. Kaiser is a spirit that passes from the chosen to the chosen, and my Essence is yours to take.")
	if not npc:askYesNo("This is the moment you truly take on the power of Kaiser. Will you accept my Essence?") then
		npc:sayOk("Come to me when you are ready. I will wait in #m400000001#.")
		return
	end
	if not kaiser.advance(npc, user, quest, kaiser.job.kaiser4, kaiser.medal.successor, kaiser.shield.truth) then
		return
	end
	npc:sayOk("My will is yours now. Grow with its strength. I will return when you are ready to become the Grand Kaiser.")
end

-- Former Kaiser (3000011), Great Temple Interior: 25712, then 25713
function kaiserJob.formerKaiser(npc: Npc, user: User)
	local call = user:quest(kaiser.quest.callOfTheKaiser)
	if call.state == kaiser.kNotStarted and call:canStart(npc.id) then
		kaiserJob.callOfTheKaiser(npc, user, call)
		return
	end
	local grand = user:quest(kaiser.quest.grandKaiser)
	if grand.state == kaiser.kNotStarted and grand:canStart(npc.id) then
		pantheon.offer(npc, grand)
		return
	end
	if grand.state == kaiser.kStarted and grand:canComplete(npc.id) then
		pantheon.finish(npc, grand)
		return
	end
	npc:sayOk("Kaiser's soul remains in Grandis eternally.")
end

return kaiserJob
