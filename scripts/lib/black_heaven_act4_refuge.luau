--!strict
local core = require("lib/black_heaven_core")
local direction = require("lib/direction")
local common = require("lib/black_heaven_act4_common")

local F = common.field
local N = common.npc
local M = common.mob
local Q = common.quest
local R = common.recordKey
local I = common.item
local K = common.scene
local S = common.step
local U = common.units

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

type Part = { id: number, count: number }

local partsLeft: { Part } = {
	{ id = I.bentPlate, count = 10 },
	{ id = I.giantScrew, count = 2 },
}
local partsRight: { Part } = {
	{ id = I.uselessBulb, count = 1 },
	{ id = I.blinkingLight, count = 2 },
}

local defenceSeconds = 120
local giantDelaySeconds = 60
local defenceTimer = "refuge"
local giantTimer = "giant"
local towerCameraSpeed = 500
local towerTop = { x = 298, y = -2400 }
local refugeFloorY = 58
local towerFloorY = 28
local transmitterFloorY = 52
local conveyorY = -162
local startPortal = 0
local beamMs = 2500
local unmaskMs = 1500

local giantAndroidSpot = { x = 1700, y = 58 }

local watchmanSpots: { [number]: { { x: number, y: number } } } = {
	[F.towerMid] = {
		{ x = 700, y = -784 },
		{ x = 300, y = -1594 },
		{ x = 1200, y = -1594 },
		{ x = 600, y = -2348 },
		{ x = 500, y = -3900 },
	},
	[F.towerTop] = {
		{ x = 0, y = -784 },
		{ x = 800, y = -1594 },
		{ x = 300, y = -2348 },
		{ x = 600, y = -3900 },
	},
}

local dpadSequence = { 7, 6, 5, 4 }

local function hasAll(user: User, parts: { Part }): boolean
	for _, item in parts do
		if user:itemCount(item.id) < item.count then
			return false
		end
	end
	return true
end

local function takeAll(user: User, parts: { Part })
	for _, item in parts do
		user:removeItem(item.id, item.count)
	end
end

local function heartOfTheMachine(user: User)
	common.setRecord(user, R.monoeye, "1")
	core.complete(user, Q.heart)
end

local function refugeIntro(user: User)
	common.talk(user)
	core.say(user, N.oneEyeRefuge, 0, "Don't mind the mess, Squishies. Welcome to our refuge!")
	core.me(user, "You're an android. Why would you help us?")
	core.say(user, N.oneEyeRefuge, 0, "Not every android takes orders from Gelimer. Some of us rolled off the line with a little something extra. A heart, you might say.")
	core.say(user, N.threeHands, 0, "One-Eye, dear, stop showing off. ...Oh my. Real humans. And three tiny archers!")
	core.say(user, N.bitterbot, 0, "Great. Squishies. Do you two have any idea what Gelimer does to androids who hide humans?")
	core.say(user, N.gupi, 0, "We won't stay long. We need to get aboard Black Heaven.")
	core.say(user, N.oneEyeRefuge, 0, "Then there's only one road up. Come, let me show you.")
	common.endScene(user)
	heartOfTheMachine(user)
	common.markSeen(user, K.refuge)
end

local function offerPartsLeft(user: User)
	local quest = user:quest(Q.partsLeft)
	if quest.state ~= 0 then
		return
	end
	common.talk(user)
	core.say(user, N.bitterbot, 0, "Mom wants parts? Fine. Go left, where the patrol androids wander. Bring back #b10 Bent Iron Plates#k and #b2 Giant Screws#k.")
	local going = core.ask(user, N.bitterbot, 0, "Well? Are you going, or are you scared of a little scrap?")
	common.endScene(user)
	if not going then
		user:message("Talk to Bitterbot when you're ready to collect the helmet parts.")
		return
	end
	quest:forceStart()
	user:message("Go left and collect 10 Bent Iron Plates and 2 Giant Screws from the Bomber Androids.")
end

local function offerPartsRight(user: User)
	local quest = user:quest(Q.partsRight)
	if quest.state ~= 0 then
		return
	end
	common.talk(user)
	core.say(user, N.bitterbot, 0, "Still here? Ugh. Mom needs eyes for that silly head now. Go right this time.")
	local going = core.ask(user, N.bitterbot, 0, "Bring #b1 Useless Bulb#k and #b2 Blinking Lights#k. And try not to get yourself scrapped.")
	common.endScene(user)
	if not going then
		user:message("Talk to Bitterbot when you're ready to collect more helmet parts.")
		return
	end
	quest:forceStart()
	user:message("Go right and collect 1 Useless Bulb and 2 Blinking Lights from the Bomber Androids.")
end

local helmetPartsLeftDone = "2"
local helmetBuilt = "3"

local function settlePartsLeftStep(user: User)
	if common.record(user, R.androidHelmet) ~= helmetBuilt then
		common.setRecord(user, R.androidHelmet, helmetPartsLeftDone)
	end
	core.finishStep(user, S.partsLeft, U.partsLeft)
	core.step(user, S.partsRight, false)
end

local function settlePartsRightStep(user: User)
	core.finishStep(user, S.partsRight, U.partsRight)
end

local function turnInPartsLeft(user: User): boolean
	local quest = user:quest(Q.partsLeft)
	if quest.state ~= 1 then
		return quest.state == 2
	end
	if not hasAll(user, partsLeft) then
		common.talk(user)
		core.sayLast(user, N.bitterbot, 0, "That's not 10 plates and 2 screws. Can squishies even count?")
		common.endScene(user)
		return false
	end
	takeAll(user, partsLeft)
	quest:forceComplete()
	settlePartsLeftStep(user)
	common.talk(user)
	core.say(user, N.bitterbot, 0, "Huh. You actually did it. Don't expect a thank-you.")
	core.say(user, N.threeHands, 0, "Lovely plates! Now the head needs eyes. Bitterbot, tell them what to fetch, dear.")
	common.endScene(user)
	return true
end

local function turnInPartsRight(user: User): boolean
	local quest = user:quest(Q.partsRight)
	if quest.state ~= 1 then
		return quest.state == 2
	end
	if not hasAll(user, partsRight) then
		common.talk(user)
		core.sayLast(user, N.bitterbot, 0, "One bulb, two blinking lights. It's not hard. Unless you're a squishy, I guess.")
		common.endScene(user)
		return false
	end
	takeAll(user, partsRight)
	quest:forceComplete()
	settlePartsRightStep(user)
	common.talk(user)
	core.say(user, N.bitterbot, 0, "...Fine. Here. You'd better not break Mom's heart with this stupid plan.")
	core.say(user, N.threeHands, 0, "Wonderful! Come and see me, Squishy. Let's put your new face together.")
	common.endScene(user)
	return true
end

local function completeHelmet(user: User)
	local quest = user:quest(Q.helmet)
	if quest.state == 2 then
		return
	end
	core.complete(user, Q.helmet)
	common.setRecord(user, R.androidHelmet, helmetBuilt)
	common.talk(user)
	core.say(user, N.threeHands, 0, "Plates, screws, one silly bulb and two blinking lights. Perfect! Now hold still while I measure your head...")
	core.say(user, N.oneEyeRefuge, 0, "Three-Hands! The perimeter alarm! A patrol just picked up our signal!")
	core.say(user, N.bitterbot, 0, "I told you. I TOLD you! They followed the squishies here!")
	common.endScene(user)
	core.go(user, F.refugeAlarm)
end

local function driveRefuge(user: User)
	if common.record(user, R.androidHelmet) == "" then
		common.setRecord(user, R.androidHelmet, "1")
	end
	local left = user:questState(Q.partsLeft)
	if left == 2 then
		settlePartsLeftStep(user)
	end
	if user:questState(Q.partsRight) == 2 then
		settlePartsRightStep(user)
	end
	if left == 0 then
		offerPartsLeft(user)
		return
	end
	if left == 1 then
		if not hasAll(user, partsLeft) then
			user:message("Bring Bitterbot 10 Bent Iron Plates and 2 Giant Screws from the left.")
			return
		end
		turnInPartsLeft(user)
	end
	local right = user:questState(Q.partsRight)
	if right == 0 then
		offerPartsRight(user)
		return
	end
	if right == 1 then
		if not hasAll(user, partsRight) then
			user:message("Bring Bitterbot 1 Useless Bulb and 2 Blinking Lights from the right.")
			return
		end
		turnInPartsRight(user)
	end
	if user:questState(Q.helmet) ~= 2 then
		completeHelmet(user)
		return
	end
	common.chainAfterGap(user, "attack")
end

part.enter["enter_350040100"] = function(user: User, _field: Field)
	user:removeFollowers()
	if not common.seen(user, K.refuge) then
		refugeIntro(user)
		core.go(user, F.towerView)
		return
	end
	driveRefuge(user)
end

part.enter["enter_350040110"] = function(user: User, _field: Field)
	if common.seen(user, K.towerView) then
		core.go(user, F.refuge)
		return
	end
	direction.begin(user)
	user:delay(500)
	direction.cameraTo(user, towerTop.x, towerTop.y, towerCameraSpeed)
	user:delay(1500)
	direction.cameraHome(user, towerCameraSpeed)
	direction.finish(user)
	common.talk(user)
	core.say(user, N.oneEyeRefuge, 0, "That's the Central Tower. Every new android Gelimer builds climbs it and steps onto the teleporter at the top.")
	core.say(user, N.oneEyeRefuge, 0, "One flash, and up it goes onto Black Heaven. But the teleporter scans whatever steps on it. Flesh and blood gets turned away... or turned into smoke.")
	core.say(user, N.threeHands, 0, "A scanner only reads the outside, though. Bring me the right parts and I'll build you a head it will adore.")
	core.say(user, N.bitterbot, 0, "Or you could all just go home. Nobody beats Gelimer.")
	common.endScene(user)
	common.markSeen(user, K.towerView)
	if common.record(user, R.androidHelmet) == "" then
		common.setRecord(user, R.androidHelmet, "1")
	end
	core.go(user, F.refuge)
end

part.portal["pt_350040110"] = function(user: User, portal: Portal)
	if user.fieldId == F.towerView then
		core.go(user, F.refuge)
	elseif user.fieldId == F.memory then
		core.go(user, F.tentAfter)
	else
		portal:refuse()
	end
end

part.enter["enter_350040120"] = function(user: User, _field: Field)
	if user:questState(Q.helmet) ~= 2 then
		core.go(user, F.refuge)
		return
	end
	direction.begin(user)
	common.sound(user, "explosion1")
	user:tremble(true, 0, 3)
	user:delay(1200)
	user:monologue("\r\n\r\nMetal fists pound on the refuge door.", true)
	user:delay(600)
	common.chainAfterGap(user, "attack")
end

part.portal["left_350040100"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.refuge then
		portal:refuse()
		return
	end
	if user:questState(Q.partsLeft) ~= 1 then
		user:message("Bitterbot hasn't sent you out that way.")
		portal:refuse()
		return
	end
	core.go(user, F.partsLeftField)
end

part.portal["right_350040100"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.refuge then
		portal:refuse()
		return
	end
	if user:questState(Q.partsRight) ~= 1 then
		user:message("Bitterbot hasn't sent you out that way.")
		portal:refuse()
		return
	end
	core.go(user, F.partsRightField)
end

part.enter["enter_350040130"] = function(user: User, _field: Field)
	if user:questState(Q.partsLeft) == 1 then
		user:message("Defeat Bomber Androids for 10 Bent Iron Plates and 2 Giant Screws, then head back right.")
	end
end

part.enter["enter_350040150"] = function(user: User, _field: Field)
	if user:questState(Q.partsRight) == 1 then
		user:message("Defeat Bomber Androids for 1 Useless Bulb and 2 Blinking Lights, then head back left.")
	end
end

part.portal["pt_machineOut"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.partsLeftField then
		portal:refuse()
		return
	end
	core.go(user, F.refuge, "pt_left")
end

part.portal["pt_machineOut1"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.partsRightField then
		portal:refuse()
		return
	end
	core.go(user, F.refuge, "pt_right")
end

part.portal["talk_secret1"] = function(user: User, _portal: Portal)
	user:balloonMessage("Someone scratched a tally into this wall. Hundreds of marks. Days spent hiding, maybe.", 5)
end

part.enter["enter_350040160"] = function(user: User, _field: Field)
	user:message("The refuge is quiet. One-Eye and the others are back inside.")
end

part.portal["pt_350040100"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.refugeSide then
		portal:refuse()
		return
	end
	core.go(user, F.refuge, portal.name)
end

part.quest[Q.heart] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		common.talk(user)
		core.say(user, N.oneEye, 0, "A heart in a machine. Gelimer calls it a defect. I call it the best thing that ever happened to me.")
		common.endScene(user)
		heartOfTheMachine(user)
	end,
}

part.quest[Q.partsLeft] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		offerPartsLeft(user)
	end,
	e = function(_npc: Npc, user: User, _quest: Quest)
		if turnInPartsLeft(user) and user.fieldId == F.refuge then
			offerPartsRight(user)
		end
	end,
}

part.quest[Q.partsRight] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		offerPartsRight(user)
	end,
	e = function(_npc: Npc, user: User, _quest: Quest)
		turnInPartsRight(user)
	end,
}

part.quest[Q.helmet] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user:questState(Q.partsRight) ~= 2 or user.fieldId ~= F.refuge then
			return
		end
		completeHelmet(user)
	end,
}

local function startDefence(user: User)
	common.talk(user)
	core.say(user, N.oneEyeRefuge, 0, "They're tearing at the door! Squishy, you hold them off while we hide the helmet!")
	core.say(user, N.threeHands, 0, "Two minutes. Give me two minutes, and they'll never find a thing.")
	core.say(user, N.oneEyeRefuge, 0, "And watch for the big one. Gelimer never sends a patrol without a giant to lead it.")
	common.endScene(user)
	local quest = user:quest(Q.underAttack)
	if quest.state == 0 then
		quest:forceStart()
	end
	core.go(user, F.refugeDefense)
end

local function afterDefence(user: User)
	local firstTime = user:questState(Q.underAttack) ~= 2
	core.complete(user, Q.underAttack)
	core.finishStep(user, S.target, U.target)
	core.step(user, S.infiltration, false)
	if firstTime then
		common.talk(user)
		core.say(user, N.oneEyeRefuge, 0, "Ha! Scrap, the lot of them! The refuge still stands!")
		core.say(user, N.threeHands, 0, "And the helmet is safe. It needs one last thing, though: a chip that thinks like an android.")
		core.say(user, N.oneEyeRefuge, 0, "There's one in the old tent out back. It's... been there a long time. Go on. It's all right.")
		common.endScene(user)
	end
	if user:questState(Q.stash) ~= 2 then
		core.go(user, F.tentRoom)
		return
	end
	common.chainAfterGap(user, "tower")
end

part.enter["enter_350040161"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	user:removeFollowers()
	if core.flagOf(state, "refugeSaved") or user:questState(Q.underAttack) == 2 then
		afterDefence(user)
		return
	end
	if core.flagOf(state, "defenceFailed") or core.flagOf(state, "defending") then
		common.talk(user)
		core.say(user, N.oneEyeRefuge, 0, "You're hurt, but the door still holds. Back out there, Squishy!")
		common.endScene(user)
		core.go(user, F.refugeDefense)
		return
	end
	startDefence(user)
end

part.quest[Q.underAttack] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 or user.fieldId ~= F.refugeHub then
			return
		end
		startDefence(user)
	end,
}

part.enter["enter_350040170"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil or core.flagOf(state, "refugeSaved") then
		return
	end
	user:showClock(common.remaining(state, "defenceDeadline", defenceSeconds))
	user:balloonMessage("Protect the refuge for two minutes!", 3)
end

local function turnInChip(user: User)
	local quest = user:quest(Q.stash)
	if quest.state ~= 1 then
		return
	end
	if user:itemCount(I.computerChip) < 1 then
		user:message("You need the Computer Chip from the tent.")
		return
	end
	common.talk(user)
	core.say(user, N.oneEye, 0, "You found it. That chip... belonged to our little one.")
	core.say(user, N.threeHands, 0, "When Gelimer scrapped the old models, this was all we managed to save. Every memory our child ever had.")
	core.say(user, N.oneEye, 0, "With it inside your helmet, the scanner will see an android. Here. Let it show you who it was.")
	common.endScene(user)
	user:removeItem(I.computerChip, 1)
	quest:forceComplete()
	core.go(user, F.memory)
end

local function searchTent(user: User)
	local quest = user:quest(Q.stash)
	if quest.state == 2 then
		return
	end
	if user:itemCount(I.computerChip) < 1 then
		if not user:canHold(I.computerChip, 1) then
			user:message("Make room in your Etc inventory first.")
			return
		end
		common.talk(user)
		core.plain(user, N.tent, "Under a folded tarp sits a small box. Inside, wrapped in a tiny blanket, is a single computer chip.")
		common.endScene(user)
		user:gainItem(I.computerChip, 1)
	end
	if quest.state == 0 then
		quest:forceStart()
	end
	turnInChip(user)
end

part.enter["enter_350040190"] = function(user: User, _field: Field)
	core.spawnNpc(user, N.oneEye, -120, refugeFloorY)
	local stash = user:questState(Q.stash)
	if stash == 2 then
		core.go(user, F.tentAfter)
		return
	end
	if stash == 1 and user:itemCount(I.computerChip) > 0 then
		turnInChip(user)
		return
	end
	common.talk(user)
	local look = core.ask(user, N.oneEye, 0, "The tent is right there. Will you look inside for me?")
	common.endScene(user)
	if look then
		searchTent(user)
		return
	end
	user:message("Search the Tent, then bring the chip to One-Eye.")
end

part.quest[Q.stash] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		if user.fieldId ~= F.tentRoom and user.fieldId ~= F.tentAfter then
			return
		end
		searchTent(user)
	end,
	e = function(_npc: Npc, user: User, _quest: Quest)
		turnInChip(user)
	end,
}

part.enter["enter_350040191"] = function(user: User, _field: Field)
	if user:questState(Q.stash) ~= 2 then
		core.go(user, F.tentRoom)
		return
	end
	direction.begin(user)
	user:blind(true, 200, 0, 0, 0, 600)
	user:delay(600)
	user:blind(false, 0, 0, 0, 0, 1200)
	user:monologue("\r\n\r\nA memory that isn't yours. Rows of dark androids, waiting at the foot of the tower to be melted down.")
	user:monologue("\r\nA small voice in the dark: 'Unit 24601, reporting. Mom? Dad? I don't want to go up the tower.'")
	user:monologue("\r\nThen nothing at all.", true)
	user:delay(600)
	core.go(user, F.tentAfter)
end

part.enter["enter_350040192"] = function(user: User, _field: Field)
	if user:questState(Q.stash) ~= 2 then
		core.go(user, F.tentRoom)
		return
	end
	core.spawnNpc(user, N.oneEye, -120, refugeFloorY)
	core.spawnNpc(user, N.threeHands, -40, refugeFloorY)
	common.talk(user)
	core.say(user, N.threeHands, 0, "There. The chip is in, and the helmet is finished. Serial number 24601. Wear it proudly, Squishy.")
	core.say(user, N.oneEye, 0, "Climb the Central Tower and step onto the teleporter. To anything up there, you'll be just one more new android.")
	core.say(user, N.gupi, 1, "We'll climb with you as far as the teleporter. Let's go! Rah!")
	common.endScene(user)
	common.chain(user, "tower")
end

local function patrolBriefing(user: User)
	common.talk(user)
	core.say(user, N.gupi, 0, "Central Tower Watchmen patrol every floor. Your helmet fools them from a distance, but get too close and they'll know.")
	core.say(user, N.dolpi, 0, "If one catches you, you'll be thrown back to the bottom of that floor.")
	core.say(user, N.lepi, 0, "Or you could just smack them. They aren't very sturdy. Sorry, Watchmen.")
	common.endScene(user)
	core.complete(user, Q.ambush)
end

part.enter["enter_350040200"] = function(user: User, _field: Field)
	common.follow(user)
	local briefed = user:questState(Q.ambush) == 2
	if not briefed then
		common.setRecord(user, R.underAttack, "1")
		core.spawnNpc(user, N.gupiActor, -930, -272)
	end
	if not common.seen(user, K.tower) then
		common.talk(user)
		core.say(user, N.dolpi, 1, "Look at you in that helmet. You'd fool your own mother.")
		core.say(user, N.lepi, 1, "Sorry, but it's a little creepy.")
		core.say(user, N.gupi, 0, "Patrol units ahead. Talk to me before we start up the tower.")
		common.endScene(user)
		common.markSeen(user, K.tower)
	end
	if briefed then
		user:message("Climb to the top of the Central Tower.")
	else
		user:message("Talk to Gupi, then climb to the top of the Central Tower.")
	end
end

part.quest[Q.ambush] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 then
			return
		end
		patrolBriefing(user)
	end,
}

part.portal["pt_350040200"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.tower then
		portal:refuse()
		return
	end
	if user:questState(Q.ambush) ~= 2 then
		patrolBriefing(user)
	end
	core.go(user, F.towerMid)
end

part.enter["enter_350040220"] = function(user: User, _field: Field)
	common.follow(user)
	user:message("Climb to the top. Keep away from the Central Tower Watchmen.")
end

part.enter["enter_350040240"] = function(user: User, _field: Field)
	common.follow(user)
	user:message("Almost there. Climb to the top of the tower.")
end

part.portal["pt_350040220"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.towerMid then
		portal:refuse()
		return
	end
	core.go(user, F.towerTop)
end

part.portal["pt_350040240"] = function(user: User, portal: Portal)
	if user.fieldId ~= F.towerTop then
		portal:refuse()
		return
	end
	common.next(user, "transmitter")
end

part.portal["talk_secret2"] = function(user: User, _portal: Portal)
	user:balloonMessage("A hidden ledge. Someone stashed a dented helmet here. It looks a lot like yours.", 5)
end

local function useDpad(user: User)
	if user:questState(Q.dpad) == 2 then
		core.go(user, F.farewell)
		return
	end
	common.talk(user)
	core.plain(user, N.dpad, "A panel with four arrow keys. Scratched beside them: #bB, L, A, C#k... and four tiny arrows. Up, Left, Right, Down.")
	common.endScene(user)
	for _, index in dpadSequence do
		if not core.input(user, index) then
			user:message("The panel buzzes and goes dark. Examine the D-Pad to try again.")
			return
		end
	end
	core.complete(user, Q.dpad)
	common.talk(user)
	common.sound(user, "signal_l")
	user:delay(1500)
	core.say(user, N.gupi, 1, "Listen! The teleporter's humming! You did it!")
	common.endScene(user)
	core.go(user, F.farewell)
end

part.enter["enter_350040260"] = function(user: User, _field: Field)
	if user:questState(S.unstoppable) ~= 0 then
		core.go(user, F.inspectionEntrance)
		return
	end
	if user:questState(Q.dpad) == 2 then
		core.go(user, F.farewell)
		return
	end
	common.follow(user)
	core.spawnNpc(user, N.dpad, -120, transmitterFloorY)
	if not common.seen(user, K.transmitter) then
		common.talk(user)
		core.say(user, N.gupi, 0, "There it is. The teleporter. And right next to it... a very suspicious panel.")
		core.say(user, N.lepi, 0, "Somebody scratched letters by the buttons. B... L... A... C?")
		core.say(user, N.dolpi, 0, "A code, maybe. Try it on the D-Pad.")
		common.endScene(user)
		common.markSeen(user, K.transmitter)
	end
	common.talk(user)
	local now = core.ask(user, N.dolpi, 0, "Ready to try the panel?")
	common.endScene(user)
	if now then
		useDpad(user)
		return
	end
	user:message("Examine the D-Pad by the teleporter.")
end

part.quest[Q.dpad] = {
	s = function(_npc: Npc, user: User, quest: Quest)
		if quest.state == 2 or user.fieldId ~= F.transmitter then
			return
		end
		useDpad(user)
	end,
}

part.enter["enter_350040261"] = function(user: User, _field: Field)
	if user:questState(S.infiltration) == 2 then
		core.go(user, F.beam)
		return
	end
	user:removeFollowers()
	core.spawnNpc(user, N.gupiTearful, 40, transmitterFloorY)
	core.spawnNpc(user, N.dolpiTearful, 110, transmitterFloorY)
	core.spawnNpc(user, N.lepiTearful, 180, transmitterFloorY)
	common.talk(user)
	core.say(user, N.gupi, 0, "This is as far as we go. The teleporter only takes androids, and we're... very much not.")
	core.say(user, N.dolpi, 0, "We'll get word to the Alliance. Black Heaven will have company soon. Just stay alive until then.")
	common.npcAction(user, N.lepiTearful, "cry")
	core.say(user, N.lepi, 2, "I'm not crying. There's a bolt in my eye. A big one. Sorry.")
	core.me(user, "Thank you. All three of you.")
	core.say(user, N.gupi, 1, "Go show them what a fake android can do. Rah!")
	common.endScene(user)
	core.finishStep(user, S.infiltration, U.infiltration)
	core.go(user, F.beam)
end

part.enter["enter_350040270"] = function(user: User, _field: Field)
	direction.begin(user)
	common.sound(user, "toair")
	user:delay(beamMs)
	user:monologue("\r\n\r\nThe teleporter's light swallows you whole.", true)
	user:delay(500)
	core.go(user, F.leftBehind)
end

part.enter["enter_350040280"] = function(user: User, _field: Field)
	user:setVanish(true)
	core.spawnNpc(user, N.oneEye, -200, towerFloorY)
	core.spawnNpc(user, N.threeHands, -120, towerFloorY)
	core.spawnNpc(user, N.bitterbot, -20, towerFloorY)
	common.talk(user)
	core.say(user, N.bitterbot, 0, "They'll never stop Gelimer. You know that, right?")
	core.say(user, N.oneEye, 0, "Maybe not. But that Squishy has something Gelimer never built into anything.")
	core.say(user, N.threeHands, 0, "A heart that chooses for itself. Come inside, Bitterbot. It's getting cold.")
	core.removeNpc(user, N.oneEye)
	core.removeNpc(user, N.threeHands)
	common.npcAction(user, N.bitterbot, "unmask")
	user:delay(unmaskMs)
	common.npcAction(user, N.bitterbot, "standBeril")
	core.plain(user, N.beryl, "A heart that chooses... How touching.")
	core.plain(user, N.beryl, "Climb as high as you like, little hero. Gelimer's true purpose hasn't even begun.")
	common.endScene(user)
	user:setVanish(false)
	core.go(user, F.shipView)
end

part.enter["enter_350040290"] = function(user: User, _field: Field)
	direction.begin(user)
	user:setVanish(true)
	user:delay(500)
	user:monologue("\r\n\r\nHigh above the Scrapyard, the Black Heaven drifts like a second sky.")
	user:monologue("\r\nAnd somewhere on its deck, a brand-new android is about to arrive.", true)
	user:delay(500)
	user:setVanish(false)
	core.go(user, F.inspectionEntrance)
end

part.enter["enter_350042000"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	if core.flagOf(state, "scanned") then
		core.go(user, F.inspection)
		return
	end
	core.step(user, S.unstoppable, false)
	user:teleport("in00")
	core.spawnNpc(user, N.scanner, 1300, conveyorY)
	direction.begin(user)
	common.sound(user, "scanner_stand")
	user:delay(1200)
	common.npcAction(user, N.scanner, "alert")
	common.sound(user, "scanner_alert")
	user:delay(800)
	direction.finish(user)
	common.talk(user)
	core.plain(user, N.scanner, "BEEP. NEW UNIT DETECTED ON THE CONVEYOR. PRESENT YOURSELF INSIDE THE MARKED ZONE.")
	core.me(user, "It wants a good look at me. Wait for the marker to reach the zone...")
	common.endScene(user)
	if not common.retryInput(user, 3, "The scanner is still waiting. Try again?") then
		user:message("Talk to Epic in the Conference Room when you want to try again.")
		core.go(user, core.hub)
		return
	end
	common.talk(user)
	core.plain(user, N.scanner, "IDENTIFICATION ACCEPTED. UNIT 24601. WELCOME ABOARD.")
	common.endScene(user)
	user:signalInstance("scanned")
	core.go(user, F.inspection)
end

part.enter["enter_350042001"] = function(user: User, _field: Field)
	local state = common.state(user)
	if state == nil then
		return
	end
	if core.flagOf(state, "shaken") then
		user:message("Slip past the inspection station to the right.")
		return
	end
	core.spawnNpc(user, N.huggingAndroid, 900, conveyorY)
	core.spawnNpc(user, N.huggingAndroidB, 1060, conveyorY)
	common.talk(user)
	core.say(user, N.huggingAndroid, 0, "Unit 24601! A new friend! Initiating the welcome hug protocol!")
	common.avatarEffect(user, "androidPre")
	common.sound(user, "failAnd_pre")
	core.me(user, "Hug... protocol? They're holding on way too tight! I have to shake them off!")
	common.endScene(user)
	common.avatarEffect(user, "androidHold")
	common.sound(user, "failAnd_hold")
	if not common.retryInput(user, 1, "Still stuck in a metal hug. Try to shake them off again?") then
		common.avatarEffect(user, "androidFail")
		user:message("Talk to Epic in the Conference Room when you want to try again.")
		core.go(user, core.hub)
		return
	end
	common.avatarEffect(user, "androidSuccess")
	common.sound(user, "failAnd_success")
	core.removeNpc(user, N.huggingAndroid)
	core.removeNpc(user, N.huggingAndroidB)
	user:signalInstance("shaken")
	user:message("You shook them off. Slip past the inspection station to the right.")
end

part.portal["350042002_east00"] = function(user: User, portal: Portal)
	if user.fieldId == F.inspection then
		local state = common.state(user)
		if not core.flagOf(state, "shaken") then
			user:message("The androids won't let go of you.")
			portal:refuse()
			return
		end
		common.next(user, "deck")
		return
	end
	if user.fieldId == F.deckHub then
		core.go(user, F.officers)
		return
	end
	portal:refuse()
end

part.hooks.attack = {
	onEnter = function(instance: Instance, user: User, fieldId: number)
		local state = instance.state
		if fieldId == F.refugeDefense and state.refugeSaved ~= true and state.defending ~= true then
			state.defending = true
			state.defenceFailed = false
			state.defenceDeadline = os.time() + defenceSeconds
			instance:setTimer(defenceTimer, defenceSeconds)
			instance:setTimer(giantTimer, giantDelaySeconds)
		elseif fieldId == F.refugeHub and state.defending == true then
			state.defending = false
			state.defenceFailed = true
			state.defenceDeadline = nil
			instance:cancelTimer(defenceTimer)
			instance:cancelTimer(giantTimer)
			instance:message(user.id, "The androids drove you back inside. Defend the refuge again when you're ready.")
		end
	end,
	onTimer = function(instance: Instance, name: string)
		local state = instance.state
		if state.defending ~= true then
			return
		end
		if name == giantTimer then
			common.spawnOnce(instance, F.refugeDefense, M.giantAndroidBoss, { giantAndroidSpot })
			common.tell(instance, F.refugeDefense, "A giant android stomps toward the refuge! Its eye is glowing!")
		elseif name == defenceTimer then
			state.defending = false
			state.refugeSaved = true
			state.defenceDeadline = nil
			instance:cancelTimer(giantTimer)
			common.tell(instance, F.refugeDefense, "The last androids retreat. The refuge holds!")
			common.warpLiving(instance, F.refugeDefense, F.refugeHub)
		end
	end,
	onMobDie = function(instance: Instance, templateId: number, fieldId: number, _killerId: number, _mobId: number)
		local state = instance.state
		if templateId ~= M.giantAndroidBoss or fieldId ~= F.refugeDefense or state.defending ~= true then
			return
		end
		state.defending = false
		state.refugeSaved = true
		state.defenceDeadline = nil
		instance:cancelTimer(defenceTimer)
		instance:cancelTimer(giantTimer)
		common.tell(instance, F.refugeDefense, "The giant android crashes down. The rest of the patrol flees!")
		common.warpLiving(instance, F.refugeDefense, F.refugeHub)
	end,
}

part.hooks.tower = {
	onEnter = function(instance: Instance, _user: User, fieldId: number)
		local spots = watchmanSpots[fieldId]
		if spots ~= nil then
			common.spawnOnce(instance, fieldId, M.watchman, spots)
		end
	end,
	onBanMap = function(instance: Instance, characterId: number, mobTemplateId: number, fieldId: number): boolean
		if mobTemplateId ~= M.watchman or watchmanSpots[fieldId] == nil then
			return false
		end
		if common.freshBan(instance, characterId) then
			instance:message(characterId, "A Watchman saw through your disguise! You're thrown back to the bottom of the floor.")
			instance:warp(characterId, fieldId, startPortal)
		end
		return true
	end,
}

part.hooks.transmitter = {
	onSignal = function(instance: Instance, name: string, _characterId: number, _a: any, _b: any, _c: any, _d: any)
		if name == "scanned" then
			instance.state.scanned = true
		elseif name == "shaken" then
			instance.state.shaken = true
		end
	end,
}

return part
