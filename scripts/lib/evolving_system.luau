--!strict
local evolution = {}

evolution.lab = 957000000
evolution.control = 957019000
evolution.links = { 957010000, 957011000, 957012000, 957013000, 957014000, 957015000, 957016000, 957017000, 957018000 }
evolution.tutorial = "evolving_tutorial"
evolution.event = "evolving_system"
evolution.timeLimit = 30 * 60

local disguise = 139
local disguiseItem = 2210091
local disguiseSeconds = 60
local eligibilityKeys = {
	[1816] = { "linkOpen6", "linkOpen7", "linkOpen8", "linkOpen9", "coreSlot1", "coreSlot2" },
	[1818] = { "q1833", "q1834", "q1836", "q1837", "q1838" },
}

function evolution.claimWarmUpReward(user: User): boolean
	local record = user:quest(1808)
	local id = tonumber(record:getEx("reward"))
	if id == nil then
		return true
	end
	if not user:gainCore(id, 1) then
		user:message("Make room in Core Storage, then speak to ESS to collect your warm-up reward.")
		return false
	end
	record:setEx("reward", "")
	return true
end

function evolution.open(npc: Npc, user: User)
	evolution.claimWarmUpReward(user)
	local info = partyQuestByButton(32)
	if info == nil or user.level < info.levelMin then
		npc:sayOk("Access denied. Your level is too low for the Evolution System.")
	elseif user:questState(1807) ~= 2 then
		npc:sayOk("Finish A World of My Making to activate the System Circuit.")
	else
		user:openUI(100)
	end
end

function evolution.isTutorial(user: User): boolean
	local run = user.partyQuest
	return run ~= nil and run.name == evolution.tutorial
end

function evolution.isRun(user: User): boolean
	local run = user.partyQuest
	return run ~= nil and (run.name == evolution.event or run.name == evolution.tutorial)
end

function evolution.onFail(instance: Instance, reason: string)
	if reason == "runTimeLimit" then
		instance:finish()
	end
end

function evolution.connect(portal: Portal, user: User, link: number)
	if not evolution.isRun(user) then
		portal:refuse()
		return
	end
	if evolution.isTutorial(user) and link ~= 1 then
		user:message("Only Link 1 is available during the warm-up.")
		portal:refuse()
		return
	end
	if link >= 6 then
		local quest = user:quest(1810 + link - 6)
		if quest.state ~= 2 and (tonumber(quest:getEx("open")) or 0) == 0 then
			portal:refuse()
			return
		end
	end
	user:warp(evolution.links[link])
end

function evolution.returnToControl(portal: Portal, user: User, link: number)
	if not evolution.isRun(user) then
		portal:refuse()
		return
	end
	user:warp(evolution.control, `link{link}`)
end

function evolution.controller(npc: Npc, user: User, number: number)
	local quest = user:quest(1826)
	if user.fieldId ~= evolution.links[6] or not evolution.isRun(user) or quest.state ~= 1 then
		npc:sayOk("The control device is offline.")
		return
	end
	if not npc:withinRange(150, 100) then
		npc:sayOk("Move closer to activate this control device.")
		return
	end
	local old = quest.record
	if #old ~= 4 then
		old = "0000"
	end
	local activated = string.sub(old, 1, number - 1) .. "1" .. string.sub(old, number + 1)
	quest:setRecord(activated)
	npc:sayOk(if activated == "1111" then "All four control devices are online." else "Control device activated.")
end

function evolution.disguised(user: User): boolean
	return user.fieldId == evolution.links[2] and evolution.isRun(user)
		and user:questState(1822) == 1 and user.morph == disguise
end

function evolution.applyDisguise(user: User)
	user:quest(1832):setRecord("")
	user:giveItemBuff(disguiseItem, "morph", disguise, disguiseSeconds)
	user:message("You have one minute to slip past the gatekeepers and reach the control device.")
end

function evolution.accessDevice(user: User, withinReach: boolean)
	if not withinReach then
		user:message("Move closer to the control device.")
	elseif evolution.disguised(user) then
		user:quest(1832):setRecord("Access")
		user:message("Control device accessed. Report to ESS.")
	else
		user:message("The device only recognizes a disguised system monster.")
	end
end

function evolution.startTutorial(user: User)
	user:createInstance(evolution.tutorial, evolution.control, false)
end

function evolution.enterLab(user: User)
	for id, keys in eligibilityKeys do
		local record = user:quest(id)
		for _, key in keys do
			if record:getEx(key) == "1" then
				record:setEx(key, "")
			end
		end
	end
	evolution.claimWarmUpReward(user)
	if user:questState(1802) == 1 then
		user:quest(1802):setRecord("done")
	end
	if user:questState(1846) == 1 and user:quest(1846):getEx("1") ~= "1" then
		user:warp(957020005)
	end
	local found = user:quest(1808).record == "find"
	local manual = user:questState(1803)
	user:showNpc(9075105, manual ~= 2 and not found)
	user:showNpc(9075006, (found or manual == 2) and user:questState(1848) ~= 2)
	user:showNpc(9075008, user:questState(1804) == 2 and user:questState(1846) ~= 2)
	user:showNpc(9075100, user:questState(1848) == 2 or user:questState(1807) == 2)
end

function evolution.report(npc: Npc, user: User, quest: Quest)
	if not evolution.isRun(user) or not quest:canComplete() then
		npc:sayOk("The mission objectives are still incomplete.")
		return
	end
	if quest:complete() then
		user:message(`{quest.name} complete.`)
	end
end

return evolution
