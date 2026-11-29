--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act2_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local K = common.scene
local M = common.mob
local R = common.record

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local ctrlPrompt = 2
local spacePrompt = 0
local ropeStrains = 4
local holdMs = 300000
local storageFloorY = 120
local storageLeftX = -500
local storageRightX = 830
local hiverOffset = 70
local baroqX = 160
local fakeNeinheartX = 60
local realNeinheartX = 260
local tiedNeinheartX = 210
local athenaX = -700
local athenaY = -118
local slapSounds = { "slap1", "slap2", "slap3", "slap4" }

local function plain(user: User, npcId: number, text: string)
	core.plain(user, npcId, text)
end

local function rationCounts(user: User): (number, number)
	return user:itemCount(common.item.hardtack), user:itemCount(common.item.starSugar)
end

local function hasRations(user: User): boolean
	local hardtack, sugar = rationCounts(user)
	return hardtack >= common.rations and sugar >= common.rations
end

local function rationHint(user: User)
	local hardtack, sugar = rationCounts(user)
	user:message(`Hardtack {math.min(hardtack, common.rations)}/{common.rations}, Star Sugar {math.min(sugar, common.rations)}/{common.rations}. Bring them to Kyrin on the Main Ship Deck.`)
end

local function athenaTalk(user: User)
	if common.questDone(user, Q.athena) then
		return
	end
	common.spawn(user, N.athenaActor, athenaX, athenaY)
	common.talk(user)
	core.say(user, N.athena, 0, `#b{user.name}#k! Welcome aboard the Lumiere. I'm glad the Alliance can count on you.`)
	core.say(user, N.athena, 0, "We sail straight into Black Wing territory. Every soldier on this ship has a job, and so do you.")
	core.me(user, "Where's Neinheart? I thought he'd be the one giving orders.")
	core.say(user, N.athena, 1, "He went below to go over the battle plans, and no one has seen him since. Kyrin runs the main deck; she may know more.")
	core.say(user, N.athena, 2, "On your way, the Resistance troops by the rail are grumbling about birds in the ration crates. Lend them a hand?")
	common.done(user)
	core.record(user, Q.athena, R.objectiveDone, "1")
	common.finishQuest(user, Q.athena)
	user:message("Talk to the Resistance soldier by the rail, then head west to the Central Ship Deck.")
end

local function sparrowScene(user: User)
	if not common.questDone(user, Q.athena) or common.questDone(user, Q.sparrows) or common.seen(user, K.sparrowCaught) then
		return
	end
	common.talk(user)
	plain(user, N.sparrowSoldier, "Hey, you! These sparrows keep raiding the ration crates. There's one now, right on top of the pile!")
	plain(user, N.sparrowSoldier, "Wait until it hops into the open, then grab it. Press #bCtrl#k when the marker is inside the zone!")
	common.done(user)
	if not core.input(user, ctrlPrompt) then
		user:message("The sparrow got away. Talk to the Resistance soldier to try again.")
		return
	end
	common.talk(user)
	plain(user, N.sparrowSoldier, "Got it! Nice reflexes. ...Though there are dozens more where that one came from.")
	plain(user, N.sparrowSoldier, "Could you tell Brighton on the central deck? He'll want to know the stores are under attack. By birds.")
	common.done(user)
	common.markSeen(user, K.sparrowCaught)
	common.startQuest(user, Q.sparrows)
	user:message("Report to Brighton on the Central Ship Deck, west of here.")
end

local quarrelOptions = {
	"Settle it with a duel. Winner takes the rations.",
	"The Knights should hand over their share.",
	"We're all on the same ship. The sparrows are the enemy, not each other.",
}
local quarrelAnswer = 2

local function quarrel(user: User): boolean
	if not common.questOpen(user, Q.sparrows) then
		return common.questDone(user, Q.sparrows)
	end
	common.talk(user)
	plain(user, N.angryResistance, "Admit it! The Knights grabbed the good rations and left us the crumbs!")
	plain(user, N.angryCygnus, "Says the lot who left the store hatch open for the sparrows!")
	core.say(user, N.brighton, 0, `Both of you, pipe down! ...#b{user.name}#k, good timing. Talk some sense into these two before they start swinging.`)
	while true do
		local pick = core.choice(user, N.brighton, 0, "Well? What do you tell them?", quarrelOptions)
		if pick < 0 then
			common.done(user)
			return false
		end
		if pick == quarrelAnswer then
			break
		end
		if pick == 0 then
			core.say(user, N.brighton, 0, "Great. Now they're both rolling up their sleeves. Try something else.")
		else
			plain(user, N.angryCygnus, "What?! Whose side are you on?")
			core.say(user, N.brighton, 0, "That made it worse. Try something else.")
		end
	end
	plain(user, N.angryResistance, "...The sparrows. Right. They're the ones eating our dinner.")
	plain(user, N.angryCygnus, "Fine. Truce. For now.")
	core.say(user, N.brighton, 0, "Huh. That actually worked. Thanks for the sparrow report, too.")
	common.done(user)
	common.finishQuest(user, Q.sparrows)
	return true
end

local function rationsStart(user: User)
	if not common.questDone(user, Q.sparrows) or user:questState(Q.rations) ~= 0 then
		return
	end
	common.talk(user)
	core.say(user, N.brighton, 0, "Here's the real problem. With the stores raided, the galley is short on Hardtack and Star Sugar.")
	core.say(user, N.brighton, 0, "Those sparrows didn't eat it all; they stashed it. Hunt them on your way to the main deck and bring #b50 Hardtack#k and #b50 Star Sugar#k to Kyrin.")
	common.done(user)
	common.startQuest(user, Q.rations)
	user:message("Hunt Scrounging Sparrows west of here for 50 Hardtack and 50 Star Sugar, then bring them to Kyrin on the Main Ship Deck.")
end

local function kyrinStart(user: User)
	if not common.questDone(user, Q.rations) or user:questState(Q.reportToCygnus) ~= 0 then
		return
	end
	common.talk(user)
	plain(user, N.kyrin, "Have you seen Neinheart, by the way? He was due on deck an hour ago.")
	plain(user, N.kyrin, "And this fog... we haven't had fog like this in a long while. The Empress is in the Conference Room off the waist deck. Ask her.")
	common.done(user)
	common.startQuest(user, Q.reportToCygnus)
	user:message("Go west to the Waist Deck, then into the Conference Room on the left.")
end

local function handIn(user: User)
	if not common.questOpen(user, Q.rations) or not hasRations(user) then
		return
	end
	common.talk(user)
	plain(user, N.kyrin, "Hardtack and Star Sugar! You're a lifesaver. The galley was about to riot.")
	plain(user, N.kyrin, "Keep the extras. A soldier who's fed is a soldier who fights.")
	common.done(user)
	common.finishQuest(user, Q.rations)
	common.finishStep(user, S.stomach, U.stomach)
	kyrinStart(user)
end

part.enter["enter_350020100"] = function(user: User, _field: Field)
	if not common.questDone(user, Q.athena) then
		athenaTalk(user)
		return
	end
	if not common.seen(user, K.sparrowCaught) and not common.questDone(user, Q.sparrows) then
		user:message("The Resistance soldier by the rail is having trouble with sparrows.")
	end
end

part.quest[Q.athena] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		athenaTalk(user)
	end,
}

part.quest[Q.sparrows] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		sparrowScene(user)
	end,
	e = function(_npc: Npc, user: User, _quest: Quest)
		if quarrel(user) then
			rationsStart(user)
		end
	end,
}

part.quest[Q.rations] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		rationsStart(user)
	end,
	e = function(_npc: Npc, user: User, _quest: Quest)
		handIn(user)
	end,
}

part.portal["pt_birdcatch"] = function(user: User, _portal: Portal)
	sparrowScene(user)
end

part.portal["pt_birdhunt0"] = function(user: User, portal: Portal)
	if not common.seen(user, K.sparrowCaught) and not common.questDone(user, Q.sparrows) then
		user:message("Help the Resistance soldier with the sparrows first.")
		portal:refuse()
		return
	end
	core.go(user, F.sparrowFront, "east00")
end

part.portal["east_birdhunt0"] = function(user: User, _portal: Portal)
	core.go(user, F.frontDeck, "west00")
end

part.portal["west_birdhunt0"] = function(user: User, _portal: Portal)
	core.go(user, F.centralDeck, "east00")
end

part.portal["pt_birdhunt1"] = function(user: User, portal: Portal)
	if user.fieldId == F.mainDeck then
		core.go(user, F.sparrowCentral, "west00")
		return
	end
	if user.fieldId ~= F.centralDeck then
		portal:refuse()
		return
	end
	if user:questState(Q.rations) == 0 then
		user:message("Brighton wants a word with you first.")
		portal:refuse()
		return
	end
	core.go(user, F.sparrowCentral, "east00")
end

part.portal["east_birdhunt1"] = function(user: User, _portal: Portal)
	core.go(user, F.centralDeck, "west00")
end

part.portal["west_birdhunt1"] = function(user: User, _portal: Portal)
	core.go(user, F.mainDeck, "east00")
end

part.portal["350020120_west"] = function(user: User, portal: Portal)
	if user:questState(Q.reportToCygnus) == 0 then
		if common.questOpen(user, Q.rations) then
			rationHint(user)
		else
			user:message("Kyrin wants a word with you first.")
		end
		portal:refuse()
		return
	end
	common.next(user, "lumiere")
end

part.enter["enter_350020110"] = function(user: User, _field: Field)
	if common.questOpen(user, Q.sparrows) then
		if quarrel(user) then
			rationsStart(user)
		end
		return
	end
	if common.questDone(user, Q.sparrows) and user:questState(Q.rations) == 0 then
		rationsStart(user)
		return
	end
	if common.questOpen(user, Q.rations) then
		rationHint(user)
	end
end

part.enter["enter_birdhunt1"] = function(user: User, _field: Field)
	if common.questOpen(user, Q.rations) then
		rationHint(user)
	end
end

local function siblingsGreeting(user: User)
	if common.seen(user, K.siblings) then
		return
	end
	common.talk(user)
	core.say(user, N.gupi, 0, `Rah! #b{user.name}#k! Fancy meeting you up here!`)
	core.say(user, N.dolpi, 0, "We're on lookout duty. Nothing out there but fog. Lots and lots of fog.")
	core.say(user, N.lepi, 1, "Sorry, we can't help with the sparrows. Lookout duty. Very important.")
	common.done(user)
	common.markSeen(user, K.siblings)
end

part.enter["enter_350020120"] = function(user: User, _field: Field)
	siblingsGreeting(user)
	if common.questOpen(user, Q.rations) then
		if hasRations(user) then
			handIn(user)
		else
			rationHint(user)
		end
		return
	end
	if common.questDone(user, Q.rations) and user:questState(Q.reportToCygnus) == 0 then
		kyrinStart(user)
		return
	end
	if user:questState(Q.reportToCygnus) ~= 0 then
		user:message("Go west to the Waist Deck, then into the Conference Room on the left.")
	end
end

local function conference(user: User)
	if not common.questOpen(user, Q.reportToCygnus) then
		return
	end
	common.talk(user)
	core.say(user, N.cygnus, 0, `#b{user.name}#k, I'm glad you came. The commanders were to meet here, but Neinheart never arrived.`)
	core.say(user, N.claudine, 0, "It isn't like him to be late. Not with Baroq still unaccounted for.")
	core.me(user, "Baroq?")
	core.say(user, N.claudine, 3, "A Black Wing commander and a master of disguise. He could be wearing any face on this ship.")
	core.say(user, N.cygnus, 2, "...Then we must find Neinheart before Baroq does.")
	common.done(user)
	common.finishQuest(user, Q.reportToCygnus)
end

local function neinheartStart(user: User)
	if not common.questDone(user, Q.reportToCygnus) or user:questState(Q.findNeinheart) ~= 0 then
		return
	end
	common.talk(user)
	core.say(user, N.cygnus, 0, "Please, search the ship. The crew quarters are down the hallway, through the door on the right of the waist deck.")
	common.done(user)
	common.startQuest(user, Q.findNeinheart)
	user:message("Search for Neinheart: the hallway is through the door on the right of the Waist Deck.")
end

part.quest[Q.reportToCygnus] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		kyrinStart(user)
	end,
	e = function(_npc: Npc, user: User, _quest: Quest)
		conference(user)
		neinheartStart(user)
	end,
}

part.quest[Q.findNeinheart] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		neinheartStart(user)
	end,
}

part.enter["enter_350020400"] = function(user: User, _field: Field)
	if common.questDone(user, Q.slap) and not common.questDone(user, S.disguise) then
		core.go(user, F.tiedUp)
		return
	end
	if common.questOpen(user, Q.reportToCygnus) then
		user:message("The Conference Room is through the door on the left.")
	elseif common.questOpen(user, Q.findNeinheart) then
		user:message("The hallway to the crew quarters is through the door on the right.")
	end
end

part.portal["350020400_left"] = function(user: User, _portal: Portal)
	core.go(user, F.conference, "out00")
end

part.portal["350020400_center"] = function(user: User, portal: Portal)
	user:message("That way leads back to the main deck. Neinheart isn't up there.")
	portal:refuse()
end

part.portal["350020400_right"] = function(user: User, portal: Portal)
	if user:questState(Q.findNeinheart) == 0 then
		user:message("Check in at the Conference Room on the left first.")
		portal:refuse()
		return
	end
	core.go(user, F.hallway, "out00")
end

part.enter["enter_350020700"] = function(user: User, _field: Field)
	if common.questOpen(user, Q.reportToCygnus) then
		conference(user)
		neinheartStart(user)
		return
	end
	if common.questDone(user, Q.reportToCygnus) and user:questState(Q.findNeinheart) == 0 then
		neinheartStart(user)
	end
end

local function neinheartFound(user: User): boolean
	return user:questEx(Q.findNeinheart, R.objectiveDone) == "1"
end

part.enter["enter_350020800"] = function(user: User, _field: Field)
	if common.questOpen(user, Q.findNeinheart) and not neinheartFound(user) then
		user:message("Every cabin door is locked... except the storage room at the far end of the hall.")
	end
end

part.portal["350020800_out00"] = function(user: User, _portal: Portal)
	core.go(user, F.waistDeck, "right")
end

part.portal["350020800_in00"] = function(user: User, portal: Portal)
	if user:questState(Q.findNeinheart) == 0 then
		user:message("The storage room is locked.")
		portal:refuse()
		return
	end
	core.go(user, F.storage, "out00")
end


local function realNeinheart(user: User): number
	local object = common.spawn(user, N.neinheart, realNeinheartX, storageFloorY)
	if object ~= 0 then
		user.field:npcAction(object, "down", holdMs)
	end
	return object
end

local function wrongChoice(user: User)
	common.talk(user)
	core.say(user, N.neinheart, 0, "Good. Now follow me, quickly. The others are waiting.")
	common.done(user)
	common.lock(user)
	common.avatarEffect(user, "boom")
	common.sound(user, "explosion1")
	user:tremble(false, 0, 1)
	user:delay(1500)
	common.done(user)
	common.talk(user)
	core.me(user, "(A decoy! It blew up the moment I turned my back...)")
	common.done(user)
	common.remove(user, N.neinheartFake)
	common.remove(user, N.neinheart)
	user:message("Baroq's decoy blew up in your face. Search the storage room again.")
	core.go(user, F.hallway, "in00")
end

local function rightChoice(user: User)
	common.talk(user)
	core.me(user, "Nice try. The real Neinheart would never count crates himself.")
	core.portrait(user, N.baroq, "Hah! Sharp eyes. Too sharp for your own good!")
	common.done(user)
	common.remove(user, N.neinheartFake)
	core.record(user, Q.findNeinheart, R.objectiveDone, "1")
	common.finishQuest(user, Q.findNeinheart)
	user:signalInstance("baroq")
	user:message("Baroq drops his disguise! Defeat him!")
end

local function twoNeinhearts(user: User)
	common.spawn(user, N.neinheartFake, fakeNeinheartX, storageFloorY)
	realNeinheart(user)
	common.talk(user)
	core.say(user, N.neinheart, 0, "Ah, there you are. I was just... taking stock of the supplies.")
	core.me(user, "(There's a second Neinheart lying on the floor, out cold. One of them has to be Baroq.)")
	local pick = core.choice(user, N.neinheart, 1, "Why are you staring? Come, we're late for the meeting.", {
		"The Neinheart standing on the left is the real one.",
		"The Neinheart lying on the right is the real one.",
	})
	common.done(user)
	if pick == 1 then
		rightChoice(user)
	elseif pick == 0 then
		wrongChoice(user)
	end
end

local function hiverStrikes(user: User)
	local x = math.clamp(user.x - hiverOffset, storageLeftX, storageRightX)
	common.spawn(user, N.hiver, x, storageFloorY, true)
	common.talk(user)
	plain(user, N.hiver, "That's enough playtime, Baroq.")
	common.done(user)
	common.lock(user)
	common.npcAction(user, N.hiver, "swing")
	common.sound(user, "swing1")
	user:delay(600)
	user:tremble(false, 0, 1)
	user:fadeInOut(200, 1500, 500, 255)
	user:delay(1700)
	common.done(user)
end

local function slapScene(user: User)
	common.remove(user, N.neinheartFake)
	common.spawn(user, N.cygnus, baroqX, storageFloorY)
	common.talk(user)
	core.voice(user, "faker/1")
	core.say(user, N.cygnus, 0, "Ah... please, stop! It's me. You wouldn't raise your hand to your own Empress, would you?")
	local pick = core.choice(user, N.cygnus, 1, "Look at me. Are you really going to hit me?", {
		"Slap her. That's Baroq, not the Empress!",
		"Lower your hand. You just can't do it...",
	})
	if pick == 0 then
		common.sound(user, slapSounds[math.random(#slapSounds)])
		core.say(user, N.cygnus, 2, "Ow! Ow! That actually hurt!")
		core.portrait(user, N.baroq, "Tch. No respect for royalty these days.")
	else
		core.me(user, "(...I can't. Even knowing it's Baroq, I can't hit that face.)")
		core.portrait(user, N.baroq, "Hah! Soft-hearted, just like the rest of your Alliance!")
	end
	common.done(user)
	hiverStrikes(user)
	common.remove(user, N.cygnus)
	common.remove(user, N.hiver)
	common.finishQuest(user, Q.slap)
	core.go(user, F.tiedUp)
end

local function baroqPhase(user: User)
	realNeinheart(user)
	if core.flagOf(common.state(user), "baroqDown") then
		slapScene(user)
		return
	end
	user:signalInstance("baroq")
	user:message("Baroq is still here! Defeat him!")
end

part.portal["350021300_out00"] = function(user: User, _portal: Portal)
	if user:questState(Q.findNeinheart) == 2 and not common.questDone(user, Q.slap) and core.flagOf(common.state(user), "baroqDown") then
		slapScene(user)
		return
	end
	core.go(user, F.hallway, "in00")
end

part.enter["enter_350021300"] = function(user: User, _field: Field)
	local find = user:questState(Q.findNeinheart)
	if find == 1 and not neinheartFound(user) then
		twoNeinhearts(user)
		return
	end
	if find == 2 and not common.questDone(user, Q.slap) then
		baroqPhase(user)
		return
	end
	if common.questDone(user, Q.slap) and not common.questDone(user, S.disguise) then
		core.go(user, F.tiedUp)
	end
end

part.quest[Q.slap] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		if user.fieldId == F.storage and user.instanceId ~= 0 then
			slapScene(user)
			return
		end
		common.finishQuest(user, Q.slap)
	end,
}

local function breakFree(user: User, neinheart: number)
	for strain = 1, ropeStrains do
		if not core.input(user, spacePrompt) then
			break
		end
		common.avatarEffect(user, "prisoned_shake")
		if neinheart ~= 0 then
			user.field:npcAction(neinheart, "prisoned_shake")
		end
		if strain < ropeStrains then
			user:message(`The rope gives a little... ({strain}/{ropeStrains})`)
		end
	end
	common.lock(user)
	common.avatarEffect(user, "prisoned_bang")
	common.sound(user, "metaldown")
	user:delay(1500)
	if neinheart ~= 0 then
		user.field:npcAction(neinheart, "unprisoned")
	end
	user:delay(1000)
	common.done(user)
end

part.enter["enter_350022000"] = function(user: User, _field: Field)
	if common.questDone(user, S.disguise) then
		common.nextAfterGap(user, "raid")
		return
	end
	local neinheart = common.spawn(user, N.neinheart, tiedNeinheartX, storageFloorY)
	common.lock(user)
	if neinheart ~= 0 then
		user.field:npcAction(neinheart, "prisoned", holdMs)
	end
	common.avatarEffect(user, "prisoned")
	user:delay(1500)
	common.done(user)
	common.talk(user)
	core.say(user, N.neinheart, 1, "You're awake. Good. I was starting to fear that blow had knocked out more than your senses.")
	core.say(user, N.neinheart, 0, "That was Hiver who struck you. Baroq's partner. They tied us both to this barrel. How thoughtful.")
	core.say(user, N.neinheart, 0, "The rope is old. Strain against it hard enough and it will give. Mash #bSpace#k and put your back into it!")
	common.done(user)
	breakFree(user, neinheart)
	common.talk(user)
	core.say(user, N.neinheart, 0, "Well done. Now listen. Baroq never needed to fool us for long. He only needed time.")
	core.say(user, N.neinheart, 1, "That fog is cover. The Black Wings are boarding the Lumiere as we speak. To the hold, quickly!")
	common.done(user)
	common.finishStep(user, S.disguise, U.disguise)
	common.next(user, "raid")
end

part.hooks.lumiere = {
	onSignal = function(instance: Instance, name: string, _characterId: number, _a: any, _b: any, _c: any, _d: any)
		local state = instance.state
		if name ~= "baroq" or state.baroqDown == true then
			return
		end
		if instance:mobCount(F.storage, M.baroq) == 0 then
			instance:spawnMobs(F.storage, M.baroq, baroqX, storageFloorY, 1)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, _mobId: number)
		if templateId ~= M.baroq or fieldId ~= F.storage or instance.state.baroqDown == true then
			return
		end
		instance.state.baroqDown = true
		common.tell(instance, F.storage, "Baroq staggers... and his shape begins to shift! Click the light bulb, or head for the door before he slips away.")
		local player = common.credited(instance, killerId, F.storage)
		if player ~= 0 then
			instance:setQuestEx(player, Q.findNeinheart, R.faker, "1")
		end
	end,
}

return part
