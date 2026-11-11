--!strict
local luminous = require("lib/luminous")
local advancement = require("lib/luminous_advancement")
local direction = require("lib/direction")
local story = {}
local fields = luminous.field

local openings = {
	[25560] = "The darkness is powerful, but I cannot let it hurt Lania again. I learned to control light once. I can learn to control this power too.",
	[25561] = "I should practice away from Lania's home. Defeating ten Bubblings will help me learn how the light and darkness respond.",
	[25562] = "My control is improving, but I still need answers. Someone in Ellinia must remember Aurora.",
	[25566] = "Please be careful with the books! If you must search, look in those three places in the library. There is no need to tear everything apart!",
	[25567] = "I will keep searching for Aurora's records. Could you defeat twenty Royal Fairies while I look? Please give me a little time!",
	[25568] = "Lolo's scroll carries the Aurora emblem. I should open it and see what survived the years.",
	[25569] = "This is all you found? Scraps and riddles? The anger is rising again... I cannot hold it back!",
	[25572] = "You want answers, and I need help clearing dangerous creatures from the forest. Help me, and I will tell you what I know of Aurora.",
	[25578] = "The way to Harmony is hidden in four paradoxes: cold flame, hot chill, destructive creation, and eyes that see darkness.",
	[25584] = "The lantern holds all four powers. Take it to the Golem Temple Entrance, then enter the secluded doorway at the eastern end to perform the ritual.",
	[25585] = "The ritual is complete. The Vampiric Lantern can finally carry me home to Harmony.",
	[25586] = "You are still my friend, Luminous, but the darkness is speaking through you. Do not mistake its anger for strength.",
	[25587] = "If words cannot reach you, face me. Remember the light you once protected. Remember the people who are waiting for you.",
}

local instant = { [25560] = true, [25562] = true, [25572] = true, [25578] = true, [25586] = true }

function story.start(npc: Npc, user: User, quest: Quest)
	if not luminous.isLuminous(user) or quest.state == 2 then return end
	if not npc:askAccept(openings[quest.id] or `Are you ready for #b{quest.name}#k?`) then return end
	if not luminous.start(npc, quest) then return end
	if quest.id == 25566 then
		user:warp(fields.searchLibrary)
	elseif quest.id == 25569 then
		user:createInstance("luminous_dark_rage", fields.rageLibrary)
	elseif quest.id == 25587 then
		user:createInstance("luminous_spar", fields.spar)
	elseif instant[quest.id] then
		luminous.complete(npc, quest)
	end
end

function story.finish(npc: Npc, user: User, quest: Quest)
	if not luminous.isLuminous(user) then return end
	if quest.id == 25566 then
		npc:sayNext("There is no complete Aurora record here. Lolo is trembling. I should calm down and give him time to search.")
	end
	if luminous.complete(npc, quest) and quest.id == 25566 then user:warp(fields.darkLibrary) end
end

function story.search(npc: Npc, user: User, index: number)
	local quest = user:quest(25566)
	if not luminous.isLuminous(user) or user.fieldId ~= fields.searchLibrary or quest.state ~= 1 then return end
	local observations = {
		"These books describe magic developed long after my time. There is no mention of Aurora.",
		"Dusty scrolls and faded diagrams... None of these contain the knowledge I need.",
		"Another empty shelf. Has every trace of Aurora disappeared? Why is finding an answer so difficult?",
	}
	npc:sayOk(observations[index], { playerSpeaks = true })
	quest:setEx(`c{index}`, "1")
	if quest:canComplete() then user:message("You searched all three locations. Finish Terror of the Library in your quest window.") end
end

function story.library(user: User)
	if not luminous.isLuminous(user) then return end
	if user:quest(25505):getEx("route") == "" then user:quest(25505):setEx("route", "1") end
	local search = user:quest(25566)
	if search.state == 1 then
		if user.fieldId ~= fields.searchLibrary then user:warp(fields.searchLibrary) end
		return
	end
	if user.fieldId == fields.searchLibrary then user:warp(fields.darkLibrary) end
	if user:quest(25569).state == 1 then
		user:createInstance("luminous_dark_rage", fields.rageLibrary)
	end
	if user:quest(25564).state ~= 0 and user:quest(25570).state ~= 2 then
		if user.fieldId == fields.library or user.fieldId == 101000010 then user:warp(fields.darkLibrary) end
	elseif user.fieldId == fields.darkLibrary or user.fieldId == 101000010 then
		user:warp(fields.library)
	end
end

function story.rage(user: User)
	if not luminous.isLuminous(user) or user:quest(25569).state ~= 1 then user:warp(fields.library) end
	if user.instanceId == 0 then user:createInstance("luminous_dark_rage", fields.rageLibrary) end
	direction.begin(user, { lock = false })
	direction.talk(user, {
		{ player = true, text = "All these years, and nothing remains! Where is Aurora? Where are the answers?" },
		{ speaker = 1032208, text = "Please stop! I am trying to help!" },
		{ player = true, text = "No... This rage is not who I am. I need to get away before someone is hurt." },
	})
	direction.finish(user)
	local quest = user:quest(25569)
	quest:setRecord("1")
	if quest:complete() then user:warp(fields.ellinia) end
	user:message("Finish Dark Rage in your quest window, then return to Ellinia.")
end

function story.spar(user: User, ending: boolean)
	local quest = user:quest(25587)
	if not luminous.isLuminous(user) or quest.state ~= 1 then user:warp(fields.sanctum) end
	if user.instanceId == 0 then user:createInstance("luminous_spar", if ending then fields.sparEnd else fields.spar) end
	direction.begin(user, { lock = false })
	if not ending then
		if user.field:findNpc(1032209) == 0 then user.field:spawnNpc(1032209, -15, -128) end
		direction.talk(user, {
			{ speaker = 1032209, text = "Show me your strength, Luminous. Is it you who commands the darkness?" },
			{ player = true, text = "I do not need your permission to wield my power!" },
		})
		user:showAvatarOriented("Effect/OnUserEff.img/lightning/guard")
		user:delay(1200)
		direction.talk(user, {
			{ speaker = 1032209, text = "Listen to yourself! This anger will destroy everything you fought to protect!" },
			{ speaker = 1032205, text = "Luminous... Please come back." },
		})
		direction.finish(user)
		quest:setEx("scene", "1")
		user:warp(fields.sparEnd)
	end
	direction.talk(user, {
		{ player = true, text = "Lania? I remember... She gave me a home. I cannot let this darkness take that away." },
		{ speaker = 1032209, text = "Hold on to that memory. Your power has two sides, but the will that guides it is yours." },
	})
	direction.finish(user)
	if not user:canExchange({ [2430874] = 1 }) then
		user:message("Make a free Use inventory slot, then speak with Vieren for the Aurora Prism.")
		quest:setRecord("1")
		user:warp(fields.sanctum)
	end
	quest:setRecord("1")
	if quest:complete() then
		user:exchange({ [2430874] = 1 })
		user:warp(fields.sanctum)
	end
end

function story.readScroll(npc: Npc, user: User)
	if not luminous.isLuminous(user) or user:quest(25567).state ~= 2 then return end
	npc:sayNext("Aurora's refuge is Harmony. Its entrance is hidden from those who cannot understand the balance of light and darkness.")
	npc:sayOk("The rest of the scroll has faded. I need to find someone who remembers what these words mean.", { playerSpeaks = true })
	if not user:removeItem(2430872, 1) then return end
	user:quest(25539):setEx("read", "1")
end

function story.lantern(npc: Npc, user: User)
	if not luminous.isLuminous(user) or user.hp <= 0 then return end
	if user.fieldId ~= fields.ritual and (user.instanceId ~= 0 or bit32.band(user.field.fieldLimit, 0x40) ~= 0) then
		npc:sayOk("The Vampiric Lantern cannot carry you away from this place.")
		return
	end
	if user:quest(25585).state ~= 0 then
		user:warp(if user.fieldId == fields.sanctum then fields.library else fields.sanctum)
	end
	if user:quest(25584).state == 1 then
		if user.fieldId == fields.ritual then
			user:quest(25583):setEx("enter", "1")
			if user:quest(25584):canComplete() then user:quest(25584):complete() end
			npc:sayOk("The lantern resonates with the four paradoxes. Finish the ritual, then accept Harmony from your quest window.")
			return
		end
		user:warp(100040000)
	end
	local destinations = { [25580] = 100040300, [25581] = 100040200, [25582] = 102020300, [25583] = 101030000 }
	for _, id in { 25580, 25581, 25582, 25583 } do
		if user:quest(id).state == 1 then
			local target = destinations[id]
			user:warp(if user.fieldId == target then fields.library else target)
		end
	end
	npc:sayOk("The lantern is quiet. Speak with Grendel the Really Old about the next paradox.")
end

function story.ritualDoor(user: User): boolean
	if not luminous.isLuminous(user) or user:quest(25584).state ~= 1 then return false end
	user:createInstance("luminous_ritual", fields.ritual)
end

local npcQuests = {
	[1032100] = { 25563, 25564 },
	[1032208] = { 25564, 25565, 25566, 25567, 25569 },
	[1032001] = { 25571, 25572, 25573, 25575, 25577, 25579, 25580, 25581, 25582, 25583, 25584 },
	[1032209] = { 25585, 25586, 25587 },
}

function story.npcTalk(npc: Npc, user: User): boolean
	if not luminous.isLuminous(user) then return false end
	if user:quest(25505):getEx("route") == "" then user:quest(25505):setEx("route", "1") end
	if npc.id == 1032209 and user:quest(25587).state == 2 and not user:hasItem(2430874) then
		if user:exchange({ [2430874] = 1 }) then
			npc:sayOk("Take this Aurora Prism. It will bring you back to Harmony whenever you need me.")
		else
			npc:sayOk("Make a free Use inventory slot for your Aurora Prism.")
		end
		return true
	end
	if advancement.npcTalk(npc, user) then return true end
	if require("lib/luminous_auguries").npcTalk(npc, user) then return true end
	local ids = npcQuests[npc.id]
	if ids == nil then return false end
	for _, id in ids do
		local quest = user:quest(id)
		if quest.state == 1 and quest:canComplete(npc.id) then
			if id == 25587 then
				if not user:canExchange({ [2430874] = 1 }) then
					npc:sayOk("Make a free Use inventory slot for the Aurora Prism.")
					return true
				end
				if luminous.complete(npc, quest) then user:exchange({ [2430874] = 1 }) end
			else
				story.finish(npc, user, quest)
			end
			return true
		elseif quest.state == 0 and quest:canStart(npc.id) then
			if openings[id] then
				story.start(npc, user, quest)
			else
				luminous.offer(npc, user, quest)
				if quest.state == 1 and quest:canComplete(npc.id) then luminous.complete(npc, quest) end
			end
			return true
		end
	end
	if npc.id == 1032209 and user:quest(25587).state == 1 then
		user:createInstance("luminous_spar", if user:quest(25587):getEx("scene") == "1" then fields.sparEnd else fields.spar)
	elseif npc.id == 1032208 and user:quest(25566).state == 1 then
		user:warp(fields.searchLibrary)
	end
	return false
end

return story
