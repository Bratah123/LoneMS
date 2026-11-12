--!strict
local luminous = require("lib/luminous")
local direction = require("lib/direction")
local quests = require("lib/luminous_augury_quests")

local auguries = {}

local collections = {
	[25589] = { item = 4033328, field = 101073300, mob = 3501008, x = 18, y = 245 },
	[25592] = { item = 4033329, field = 120041900, mob = 3401011, x = -149, y = -169 },
	[25605] = { item = 4033332, field = 141050300, mob = 3502008, x = 432, y = 125 },
	[25655] = { item = 4033334, field = 252030100, mob = 8800200, x = 978, y = 513 },
}
auguries.collections = collections

local function updateAuguryCount(user: User)
	local count = 0
	for _, id in { 25591, 25593, 25597, 25608 } do
		if user:quest(id).state == 2 then count += 1 end
	end
	user:quest(25507):setRecord(tostring(count))
end

local function start(user: User, quest: Quest): boolean
	local row = quests[quest.id]
	return row ~= nil and not row.blocked and (quest.state == 1 or quest:start(row.startNpc))
end

local function complete(user: User, quest: Quest): boolean
	local row = quests[quest.id]
	if row == nil or row.blocked then return false end
	if quest.state == 2 then return true end
	if not quest:complete(row.endNpc) then return false end
	updateAuguryCount(user)
	return true
end

local function recoverCollection(user: User, id: number): boolean
	local entry = collections[id]
	local quest = user:quest(id)
	if entry == nil or quest.state ~= 1 or quest:getEx("recovered") ~= "1" then return false end
	if user:itemCount(entry.item) == 0 and not user:gainItem(entry.item, 1) then
		user:message("Make room in your ETC inventory, then speak to Vieren to recover the crystal.")
		return false
	end
	return true
end

function auguries.recoverCollection(user: User, id: number): boolean
	return recoverCollection(user, id)
end

function auguries.enterCollection(user: User, id: number)
	if not luminous.isLuminous(user) or user:quest(id).state ~= 1 then return end
	if user.instanceId == 0 then user:createInstance("luminous_augury_" .. tostring(id)) end
	user:message("Defeat the guardian to recover the crystal, then return to Vieren.")
end

function auguries.startQuest(npc: Npc, user: User, quest: Quest)
	local row = quests[quest.id]
	if row == nil or row.blocked or not luminous.isLuminous(user) then return end
	updateAuguryCount(user)
	if quest.state == 2 then return end
	if quest.state == 0 and not npc:askAccept(row.beginText) then return end
	if not start(user, quest) then
		npc:sayOk("You are not ready for this task yet.")
		return
	end
	if collections[quest.id] ~= nil then
		npc:sayOk("Retrieve the crystal from its guardian. Speak to Vieren or use the Aurora Prism when you are ready to travel.")
		return
	end
	if quest.id == 25617 then
		user:createInstance("luminous_ambush")
	elseif quest.id == 25659 then
		npc:sayOk("Use the Aurora Prism at once. Lania is in danger!")
		return
	elseif quest.id == 25660 then
		user:createInstance("luminous_destiny")
	elseif quest.id == 25661 then
		user:warp(910142100)
	elseif quest.id == 25648 then
		if complete(user, quest) then
			quest:setEx("not", "1")
			user:createInstance("luminous_guwaru")
		end
		return
	elseif quest.id == 25642 then
		user:warp(luminous.field.home)
	end
	if row.endNpc == 0 and quest:canComplete() then
		if complete(user, quest) then
			npc:sayOk(row.endText)
			if quest.id == 25651 then user:warp(luminous.field.home) end
		end
	else
		npc:sayOk(row.beginText)
	end
end

function auguries.endQuest(npc: Npc, user: User, quest: Quest)
	local row = quests[quest.id]
	if row == nil or row.blocked or not luminous.isLuminous(user) or quest.state ~= 1 then return end
	if not quest:canComplete(row.endNpc) then
		npc:sayOk(row.beginText)
		return
	end
	if not complete(user, quest) then
		npc:sayOk("Make room for your rewards, then speak to me again.")
		return
	end
	npc:sayOk(row.endText)
	if quest.id == 25617 then
		user:warp(luminous.field.home)
	elseif quest.id == 25638 then
		user:warp(910001000)
	elseif quest.id == 25659 then
		user:warp(910142090)
	elseif quest.id == 25660 then
		user:warp(910142100)
	elseif quest.id == 25661 then
		user:warp(910142120)
	elseif quest.id == 25651 then
		user:warp(luminous.field.home)
	end
end

local function startCollection(user: User, id: number)
	user:createInstance("luminous_augury_" .. tostring(id))
end

local function destinations(npc: Npc, user: User): boolean
	local labels = {}
	local ids = {}
	for _, id in { 25589, 25592, 25605, 25655 } do
		local quest = user:quest(id)
		if quest.state == 1 then
			recoverCollection(user, id)
			if user:itemCount(collections[id].item) == 0 then
				table.insert(labels, quests[id].name)
				table.insert(ids, id)
			end
		end
	end
	if user:quest(25617).state == 1 and user:quest(25616):getEx("fight") ~= "1" then
		table.insert(labels, "Return to the ambush near Lania's home")
		table.insert(ids, 25617)
	end
	if user:quest(25648).state == 2 and user:quest(25651).state ~= 2 then
		table.insert(labels, "Return to Guwaru's vestiges")
		table.insert(ids, 25649)
	end
	if #labels == 0 then return false end
	table.insert(labels, "Stay here")
	local selected = npc:askMenu("Where do you need to go?", labels) + 1
	local id = ids[selected]
	if id == nil then return true end
	if id == 25617 then user:createInstance("luminous_ambush") end
	if id == 25649 then user:createInstance("luminous_guwaru") end
	startCollection(user, id)
	return true
end

function auguries.npcTalk(npc: Npc, user: User): boolean
	if not luminous.isLuminous(user) then return false end
	if npc.id == 2133008 and user.fieldId == 930020001 and user:quest(25651).state == 2 then
		user:warp(luminous.field.home)
	end
	if npc.id == 2133008 and user:quest(25649).state == 1 and user:quest(25649).record == "1" then
		if not complete(user, user:quest(25649)) then
			npc:sayOk("Make room for your reward and speak to me again.")
			return true
		end
	end
	updateAuguryCount(user)
	for _, id in { 25589, 25592, 25605, 25655 } do recoverCollection(user, id) end
	if npc.id == 1404008 and user:quest(25515).state == 1 then
		require("lib/luminous_advancement").invitation(npc, user, user:quest(25515), true)
		return true
	end
	for id = 25588, 25661 do
		local row = quests[id]
		if row == nil or row.blocked then continue end
		local quest = user:quest(id)
		if quest.state == 1 and (row.endNpc == npc.id or (row.endNpc == 0 and row.startNpc == npc.id)) and quest:canComplete(row.endNpc) then
			auguries.endQuest(npc, user, quest)
			return true
		end
	end
	for id = 25588, 25661 do
		local row = quests[id]
		if row == nil or row.blocked then continue end
		local quest = user:quest(id)
		if quest.state == 0 and row.startNpc == npc.id and quest:canStart(npc.id) then
			auguries.startQuest(npc, user, quest)
			return true
		end
	end
	if npc.id == 1032209 or npc.id == 1032210 then
		if destinations(npc, user) then return true end
		if user:quest(25659).state == 1 or user:quest(25660).state == 1 or user:quest(25661).state == 1 then
			auguries.usePrism(npc, user)
			return true
		end
	end
	return false
end

function auguries.usePrism(npc: Npc, user: User)
	if not luminous.isLuminous(user) or user:itemCount(2430874) == 0 or user.hp <= 0 then return end
	if user.instanceId ~= 0 then
		npc:sayOk("Finish your current battle before using the Aurora Prism.")
		return
	end
	if bit32.band(user.field.fieldLimit, 0x40) ~= 0 then
		npc:sayOk("The Aurora Prism cannot reach you from this place.")
		return
	end
	if user:quest(25659).state == 1 then user:warp(910142080) end
	if user:quest(25659).state == 2 and user:quest(25660).state ~= 2 then
		user:createInstance("luminous_destiny")
	end
	if user:quest(25660).state == 2 and user:quest(25661).state ~= 2 then user:warp(910142100) end
	if user.fieldId == luminous.field.sanctum or user.fieldId == luminous.field.home then
		if destinations(npc, user) then return end
	end
	if user.fieldId ~= luminous.field.sanctum then
		user:quest(25505):setEx("prismReturn", tostring(user.fieldId))
	end
	user:warp(luminous.field.sanctum)
end

function auguries.returnFromSanctum(user: User)
	local previous = tonumber(user:quest(25505):getEx("prismReturn")) or luminous.field.ellinia
	if previous <= 0 or previous >= 900000000 or previous == luminous.field.sanctum then previous = luminous.field.ellinia end
	user:warp(previous)
end

function auguries.enterAmbush(user: User)
	if user:quest(25617).state ~= 1 then user:warp(luminous.field.home) end
	if user:quest(25616):getEx("fight") == "1" then
		auguries.endQuest(user:speaker(1032209), user, user:quest(25617))
		return
	end
	if user.instanceId == 0 then user:createInstance("luminous_ambush") end
	if user.fieldId == 910142060 then
		direction.begin(user, { lock = false })
		direction.talk(user, { { text = "Something is wrong. The path to Lania's house is filled with dark energy.", player = true } })
		direction.walkTo(user, "right")
	else
		direction.finish(user)
		user:message("Defeat the Void Priests blocking the path to Lania.")
	end
end

function auguries.startFight(user: User)
	if user.fieldId ~= 910142060 or user:quest(25617).state ~= 1 then return end
	direction.finish(user)
	user:warp(910142070)
end

function auguries.enterDisaster(user: User, finish: boolean)
	local quest = user:quest(25659)
	if quest.state ~= 1 then user:warp(luminous.field.home) end
	if not finish then
		direction.begin(user, { lock = false })
		direction.talk(user, { { text = "Lania! Where are you? Even the barrier has vanished...", player = true } })
		direction.walkTo(user, "right")
		return
	end
	direction.talk(user, { { text = "Darkness has taken Lania. You must reach her before it consumes her light.", speaker = 1032210 } })
	quest:setEx("not", "1")
	direction.finish(user)
	auguries.endQuest(user:speaker(1032210), user, quest)
end

function auguries.enterDestiny(user: User, finish: boolean)
	if user:quest(25659).state ~= 2 then user:warp(luminous.field.home) end
	local quest = user:quest(25660)
	if quest.state == 2 then user:warp(910142100) end
	quest:setEx("not", "1")
	if not start(user, quest) then user:warp(luminous.field.home) end
	if quest:canComplete() then
		auguries.endQuest(user:speaker(1032205), user, quest)
		return
	end
	if user.instanceId == 0 then user:createInstance("luminous_destiny") end
	if not finish then
		direction.begin(user, { lock = false })
		direction.talk(user, { { text = "Lania, listen to me! I will not let the darkness take you.", player = true } })
		direction.walkTo(user, "right")
	else
		direction.finish(user)
		if user.field:mobCount(9300534) == 0 then user.field:spawnMobs(9300534, 120, -35) end
		user:message("Defeat the darkness possessing Lania.")
	end
end

function auguries.tradition(user: User, stage: number)
	if user:quest(25660).state == 1 and user:quest(25660):canComplete() then
		if not complete(user, user:quest(25660)) then return end
	end
	if user:quest(25660).state ~= 2 then user:warp(luminous.field.home) end
	local quest = user:quest(25661)
	if quest.state == 2 then user:warp(luminous.field.home) end
	quest:setEx("not", "1")
	if not start(user, quest) then user:warp(luminous.field.home) end
	direction.begin(user, { lock = false })
	if stage == 0 then
		direction.talk(user, {
			{ text = "You cannot escape your origin. Your light and my darkness are bound together.", speaker = 2159359 },
			{ text = "My power does not decide who I am. I choose the people I will protect.", player = true },
		})
		direction.finish(user)
		quest:setEx("scene", "1")
		user:warp(910142110)
	elseif stage == 1 then
		direction.talk(user, {
			{ text = "Then continue your struggle. Our fates will meet again.", speaker = 2159359 },
			{ text = "The darkness has gone. Lania, come home with me.", player = true },
		})
		direction.finish(user)
		quest:setRecord("1")
		if complete(user, quest) then user:warp(910142120) end
	else
		direction.finish(user)
	end
end

function auguries.meetAgain(user: User)
	if user:quest(25661).state ~= 2 then user:warp(910142100) end
	direction.begin(user, { lock = false })
	direction.talk(user, {
		{ text = "You came back for me. I knew you would.", speaker = 1032205 },
		{ text = "Whatever comes next, I will protect our home.", player = true },
	})
	direction.finish(user)
	user:warp(luminous.field.home)
end

function auguries.enterGuwaru(user: User)
	if user:quest(25648).state ~= 2 then user:warp(300000000) end
	local quest = user:quest(25649)
	if user:quest(25651).state == 2 then user:warp(300000000) end
	user:quest(25648):setEx("not", "1")
	if quest.state == 0 and not quest:start() then user:warp(300000000) end
	if quest.state == 2 or quest.record == "1" then
		if quest.state == 1 and not complete(user, quest) then return end
		if user.fieldId ~= 930020001 then user:warp(930020001) end
		return
	end
	if user.instanceId == 0 then user:createInstance("luminous_guwaru") end
	user:message("Defeat Guwaru's Vestiges to uncover the truth behind the dark energy.")
end

return auguries
