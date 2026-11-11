--!strict
local luminous = require("lib/luminous")
local advancement = {}

local stages = {
	[25510] = { before = 2700, after = 2710, level = 30, text = "The darkness is a part of you, but it need not rule you. Walk the middle road and let the light answer it." },
	[25511] = { before = 2710, after = 2711, level = 60, text = "The crystals resonate with both sides of your power. Accept their strength and learn to hold light and darkness in equilibrium." },
	[25512] = { before = 2711, after = 2712, level = 100, text = "Light and darkness are not separate paths. I understand now: their balance is the source of my true strength." },
}

function advancement.advance(npc: Npc, user: User, quest: Quest)
	local stage = stages[quest.id]
	if stage == nil or user.job ~= stage.before or user.level < stage.level or quest.state == 2 then return end
	if not npc:askAccept(stage.text) then return end
	if not luminous.start(npc, quest) then return end
	if not luminous.complete(npc, quest) then return end
	user:setJob(stage.after)
	npc:sayOk("Your new skills are ready. Open the skill window and continue your training.")
end

local lessons = {
	[25500] = "Use dark magic until Sunfire awakens, then use light magic until Eclipse awakens. Experience both powers and return to me.",
	[25501] = "When one side gives way to the other, a moment of Equilibrium appears. Experience that balance and return to me.",
	[25503] = "Practice Pressure Void against three monsters in the training task shown in your quest window.",
	[25504] = "Practice Spectral Light against three monsters in the training task shown in your quest window.",
}

function advancement.lesson(npc: Npc, user: User, quest: Quest, ending: boolean)
	if not luminous.isLuminous(user) then return end
	if ending then
		if not quest:canComplete(npc.id) then
			npc:sayOk(lessons[quest.id] or "Keep training until you have fulfilled the task.")
			return
		end
		npc:sayNext("You have learned to guide your power instead of letting it guide you. Keep that lesson close.")
		luminous.complete(npc, quest)
	elseif npc:askAccept(lessons[quest.id] or "Are you ready to continue your training?") then
		luminous.start(npc, quest)
	end
end

function advancement.medal(npc: Npc, user: User, quest: Quest)
	if not luminous.isLuminous(user) or quest.state == 2 then return end
	if quest.id == 25518 and not user:canExchange({ [1142479] = 1 }) then
		npc:sayOk("Make one free slot in your Equip inventory for your medal.")
		return
	end
	if not luminous.start(npc, quest) or not luminous.complete(npc, quest) then return end
	if quest.id == 25518 then user:exchange({ [1142479] = 1 }) end
	npc:sayOk("Wear your medal as a reminder of the path you have chosen.")
end

function advancement.invitation(npc: Npc, user: User, quest: Quest, ending: boolean)
	if not luminous.isLuminous(user) then return end
	if ending then
		npc:sayNext("The heroes' sacrifice gave Maple World its future. I am gathering allies to protect that future. I hope that we can rely on your strength.")
		if luminous.complete(npc, quest) then user:warp(130000000) end
	else
		if not npc:askAccept("Empress Cygnus wishes to meet you. Will you hear her invitation and travel to Ereve?") then return end
		if luminous.start(npc, quest) then user:warp(913050200) end
	end
end

function advancement.npcTalk(npc: Npc, user: User): boolean
	if not luminous.isLuminous(user) then return false end
	if npc.id == 1032209 then
		for _, id in { 25510, 25511, 25512 } do
			local quest = user:quest(id)
			local stage = stages[id]
			if user.job == stage.before and user.level >= stage.level and quest.state ~= 2 then
				advancement.advance(npc, user, quest)
				return true
			end
		end
		for _, id in { 25500, 25501, 25503, 25504 } do
			local quest = user:quest(id)
			if quest.state == 1 and quest:canComplete(npc.id) then
				advancement.lesson(npc, user, quest, true)
				return true
			elseif quest.state == 0 and quest:canStart(npc.id) then
				advancement.lesson(npc, user, quest, false)
				return true
			end
		end
	elseif npc.id == 1032204 then
		for _, id in { 25518, 25519, 25520, 25521, 25522 } do
			local quest = user:quest(id)
			if quest.state == 1 or (quest.state == 0 and quest:canStart(npc.id)) then
				advancement.medal(npc, user, quest)
				return true
			end
		end
	elseif npc.id == 1032205 then
		local quest = user:quest(25516)
		if quest.state == 1 and quest:canComplete(npc.id) then
			npc:sayNext("When the memories frighten me, I remember that you came back. Whatever happened in the past, we can face the future together.")
			luminous.complete(npc, quest)
			return true
		elseif quest.state == 0 and quest:canStart(npc.id) then
			luminous.offer(npc, user, quest)
			return true
		end
	end
	return false
end

return advancement
