--!strict
local castle = {}

local quests = { 3138, 3143, 3144, 3145, 3147 }
local instructions = {
	[3138] = "A dark energy surrounds the Lion King's Castle. Will you help me investigate it?",
	[3143] = "Explore the castle as far as the Fourth Tower, then return to me with your findings.",
	[3144] = "Collect 200 Smoldering Black Goo from the monsters roaming the Lion King's Castle.",
	[3145] = "I need 50 Purification Totems to finish my research. Search the Castle Golems deep within the castle.",
	[3147] = "Defeat Prison Guard Ani and bring me the Congealed Evil. The passage at the bottom right of the Fifth Tower leads to his prison.",
}

function castle.invitation(npc: Npc, user: User, quest: Quest)
	if not npc:askAccept(instructions[3138]) then return end
	if quest.state == 0 and not quest:start() then return end
	if quest.state == 1 then user:warp(211060000) end
end

function castle.sen(npc: Npc, user: User)
	for _, id in quests do
		local quest = user:quest(id)
		if quest.state == 1 and quest:canComplete(npc.id) then
			if quest:complete(npc.id) then
				npc:sayOk("Thank you. Your findings bring us closer to understanding what happened to this castle.")
			else
				npc:sayOk("Make room for your rewards, then speak to me again.")
			end
			return
		end
	end
	for _, id in quests do
		local quest = user:quest(id)
		if quest.state == 0 and quest:canStart(npc.id) then
			if npc:askAccept(instructions[id]) then quest:start(npc.id) end
			return
		end
	end
	for _, id in quests do
		if user:quest(id).state == 1 then
			npc:sayOk(instructions[id])
			return
		end
	end
	npc:sayOk("Remain alert. The Lion King's Castle is still full of danger.")
end

function castle.enterPrison(user: User)
	if user.hp <= 0 or user.level < 115 then
		user:message("You must reach level 115 before entering Ani's prison.")
		return
	end
	if user:quest(3147).state == 0 and user:quest(3142).state == 0 then
		user:message("Speak to Sen or the chief knight before entering Ani's prison.")
		return
	end
	user:createInstance("lion_castle_ani")
end

function castle.spawnPrison(user: User)
	if user.instanceId == 0 then
		castle.enterPrison(user)
		return
	end
	if user.field:mobCount(8210013) == 0 then user.field:spawnMobs(8210013, 825, -215) end
end

function castle.discovered(user: User)
	if user.fieldId == 211060800 and user:quest(3143).state == 1 then
		user:quest(3143):setEx("expl", "1")
		user:message("You have explored deep into the castle. Return to Sen with your findings.")
	end
end

return castle
