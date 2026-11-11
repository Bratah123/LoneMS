--!strict
-- Thunderhammer (9270091), Master Forge (552000071): the Jett 2nd and 3rd job without the bulb
local jett = require("lib/jett")

local greeting = "My hammer echoes all over Maple World! There's nothing I can't fix!"

local function offerCave(field: number, ore: number)
	local count = user:itemCount(ore)
	if npc:askYesNo(`You still need #b{jett.oreCount} #t{ore}##k and you have {count}. Shall I send you back?`) then
		user:warp(field)
	end
end

local function secondJob()
	local blacksmith = user:quest(jett.quest.greatBlacksmith)
	if blacksmith.state == jett.kStarted then
		npc:sayNext("So you're the one Kyrin told me about. A true master must have the right mindset. The harder a task is, the more I want to complete it!")
		if not blacksmith:complete() then
			return
		end
	end
	if blacksmith.state ~= jett.kCompleted then
		npc:sayOk(greeting)
		return
	end
	local blueOre = user:quest(jett.quest.enhancingCore)
	if blueOre.state == jett.kNotStarted then
		jett.offerBlueOre(npc, user, blueOre)
		return
	end
	if blueOre.state == jett.kStarted then
		if not user:hasItem(jett.item.blueOre, jett.oreCount) then
			offerCave(jett.field.blueOreCave, jett.item.blueOre)
			return
		end
		if not npc:askYesNo("You have returned with the Blue Ore and more than a few stab wounds. Well done.") then
			npc:sayOk("No Blue Ore? Come now! Where's your sense of scientific adventure? The future of discovery lies before us!")
			return
		end
		if not blueOre:complete() then
			return
		end
		npc:sayNext("Give me the core and I will apply this experimental barrier. If I explode during the application, please tell the world how skilled I was.")
	end
	jett.enhanceBrokenCore(npc, user, user:quest(jett.quest.enhancingBrokenCore))
end

local function thirdJob()
	local cracked = user:quest(jett.quest.crackedCore)
	if cracked.state == jett.kNotStarted then
		jett.offerFireOre(npc, user, cracked)
		return
	end
	if cracked.state == jett.kStarted and not user:hasItem(jett.item.fireOre, jett.oreCount) then
		offerCave(jett.field.blastFurnace, jett.item.fireOre)
		return
	end
	jett.restoreCrackedCore(npc, user, cracked)
end

if user.job == jett.job.jett1 and user.level >= jett.secondJobLevel then
	secondJob()
elseif user.job == jett.job.jett2 and user.level >= jett.thirdJobLevel then
	thirdJob()
else
	npc:sayOk(greeting)
end
