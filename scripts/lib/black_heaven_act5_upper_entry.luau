--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act5_upper_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local SC = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	npc = {} :: { [string]: (Npc, User) -> () },
	quest = {} :: { [number]: core.QuestScripts },
	hooks = {} :: { [string]: core.Hooks },
}

local gateFloorY = 2
local gateNeinheartX = 1480
local gateIrvinX = 1560
local elevatorFloorY = 5
local flashbackFadeMs = 800
local flashbackAlpha = 220

local function bringCompanions(user: User)
	user:createFollower(common.follower.neinheart)
	user:createFollower(common.follower.irvin)
end

local function farewell(user: User)
	local quest = user:quest(Q.farewell)
	if quest.state == 2 then
		return
	end
	common.talkScene(user)
	core.say(user, N.cygnus, 0, "You came. Everyone who could fight has given something to bring us this far.")
	core.say(user, N.cygnus, 2, "Gelimer is somewhere at the heart of that ship. I cannot walk in there beside you... but my knights will.")
	core.say(user, N.cygnus, 1, "Promise me one thing. Whatever you find inside, come back safe.")
	core.me(user, "I promise, Empress.")
	core.say(user, N.neinheart, 0, "We enter through the hold. The decks move on their own, so stay close.")
	common.endScene(user)
	if quest.state == 0 then
		quest:forceStart()
	end
	quest:forceComplete()
	user:message("Enter the Black Heaven Hold on the right side of the gate.")
end

part.quest[Q.farewell] = {
	s = function(_npc: Npc, user: User, _quest: Quest)
		farewell(user)
	end,
}

part.enter["enter_350050000"] = function(user: User, _field: Field)
	if common.state(user) == nil or user:questState(S.within) == 2 then
		return
	end
	core.spawnNpc(user, N.neinheart, gateNeinheartX, gateFloorY)
	core.spawnNpc(user, N.irvin, gateIrvinX, gateFloorY)
	if common.seen(user, SC.gate) then
		if user:questState(Q.farewell) ~= 2 then
			user:message("Speak with Cygnus before you go in.")
		end
		return
	end
	common.talkScene(user)
	core.say(user, N.neinheart, 0, "There it is. The way into Black Heaven, exactly where Francis's blueprints said it would be.")
	core.portrait(user, N.irvin, "Huh. Gelimer always did like building things far bigger than they needed to be.")
	core.say(user, N.neinheart, 1, "The Empress came all the way to the gate. Speak with her before we go in.")
	common.endScene(user)
	common.markSeen(user, SC.gate)
	user:message("Speak with Cygnus before you go in.")
end

part.portal["in00_350050000"] = function(user: User, _portal: Portal)
	if user:questState(Q.farewell) ~= 2 then
		farewell(user)
	end
	core.go(user, F.path1, "sp")
end

local pathIntro: { [number]: string } = {
	[F.path1] = "The decks here move on their own. Jump with the belts, not against them.",
	[F.path2] = "One more hold to cross. The lift to the inner decks is at the top right.",
}

local function enterPath(user: User)
	local state = common.state(user)
	if state == nil then
		return
	end
	bringCompanions(user)
	local text = pathIntro[user.fieldId]
	if text ~= nil and common.once(user, `intro{user.fieldId}`) then
		user:balloonMessage(`Neinheart: {text}`, 5)
	end
end

part.enter["enter_350050100"] = function(user: User, _field: Field)
	enterPath(user)
end

part.enter["enter_350050200"] = function(user: User, _field: Field)
	enterPath(user)
end

type Checkpoint = { save: boolean, line: string? }

local checkpoints: { [string]: Checkpoint } = {
	col_350050100 = { save = true, line = "Irvin: Not bad! You move like a pilot dodging flak." },
	col2_350050100 = { save = true, line = "Neinheart: Halfway across. Keep your eyes on the next deck, not the drop." },
	col5_350050100 = { save = true, line = "Irvin: These belts would have shaken my old plane apart." },
	col3_350050100 = { save = true, line = "Neinheart: The springboards throw you far. Line up before you step on." },
	col4_350050100 = { save = false, line = "Irvin: Ha! Now that's what I call flying!" },
	col_350050200 = { save = true, line = "Irvin: Gelimer, Gelimer... always too clever by half." },
	col15_350050200 = { save = true, line = "Neinheart: Careful. The belts change direction on this level." },
	col2_350050200 = { save = true, line = "Irvin: Fifty years, and I'm still following that man's mess around." },
	col3_350050200 = { save = true, line = "Neinheart: Almost there. The lift is just above us." },
}

local function touchCheckpoint(user: User, portal: Portal, checkpoint: Checkpoint)
	local state = common.state(user)
	if state == nil then
		return
	end
	if checkpoint.save and state[`save{user.fieldId}`] ~= portal.name then
		user:signalInstance("save", user.fieldId, portal.name)
	end
	local line = checkpoint.line
	if line ~= nil and common.once(user, `said{portal.script}`) then
		user:balloonMessage(line, 4)
	end
end

for script, checkpoint in checkpoints do
	part.portal[script] = function(user: User, portal: Portal)
		touchCheckpoint(user, portal, checkpoint)
	end
end

local startPortal = "sp"

local function fellOff(user: User, _portal: Portal)
	local state = common.state(user)
	local saved = if state ~= nil then state[`save{user.fieldId}`] else nil
	if type(saved) == "string" and user:teleport(saved) then
		return
	end
	user:teleport(startPortal)
end

part.portal["350050100_block"] = fellOff
part.portal["350050200_block"] = fellOff

part.portal["col4_350050200"] = function(user: User, _portal: Portal)
	core.go(user, F.elevator)
end

local function spawnRiders(user: User)
	core.spawnNpc(user, N.athena, -300, elevatorFloorY, true)
	core.spawnNpc(user, N.gupi, -230, elevatorFloorY, true)
	core.spawnNpc(user, N.neinheart, -120, elevatorFloorY, true)
	core.spawnNpc(user, N.irvin, 130, elevatorFloorY)
	core.spawnNpc(user, N.belle, 230, elevatorFloorY)
	core.spawnNpc(user, N.brighton, 300, elevatorFloorY)
end

local function irvinsStory(user: User)
	common.talkScene(user)
	core.say(user, N.gupi, 0, "Rah! Everybody made it across the hold in one piece!")
	core.say(user, N.athena, 0, "Knights, Resistance, and one stubborn old pilot. Not bad company for a ride down.")
	core.say(user, N.brighton, 0, "Don't get comfortable. This lift only goes one way, and that's deeper in.")
	core.plain(user, N.belle, "Then we'd better make it count.")
	core.portrait(user, N.irvin, "Long way down. Mind if an old pilot tells you a story to pass the time?")
	core.say(user, N.neinheart, 0, "If it concerns Gelimer, I'm listening.")
	user:blind(true, flashbackAlpha, 0, 0, 0, flashbackFadeMs)
	user:delay(flashbackFadeMs)
	core.portrait(user, N.youngIrvin, "Fifty years back, the Edelstein Air Force. Best pilot in the sky, and I'd race anyone who said otherwise.")
	core.portrait(user, N.youngMartini, "And I ran the navy that kept you fed and fueled, flyboy. Don't you forget it.")
	core.portrait(user, N.youngGelimer, "Planes and ships. Toys. My work will give us soldiers who never tire, never fear and never question.")
	core.portrait(user, N.youngMartini, "Fine words. Where will you find soldiers willing to be your test subjects?")
	core.portrait(user, N.youngGelimer, "Willing? Hehehe. Who said anything about willing?")
	core.portrait(user, N.youngIrvin, "People on your tables? Count me out, Gelimer. I won't be part of that.")
	user:blind(false, 0, 0, 0, 0, flashbackFadeMs)
	user:delay(flashbackFadeMs)
	core.portrait(user, N.irvin, "Martini stayed with him. I walked away... and I've wished every day since that I'd stopped him instead.")
	core.portrait(user, N.irvin, "Remember this. Gelimer's genius is flesh and medicine, not machines. Somebody else's work is all over this ship.")
	core.say(user, N.neinheart, 1, "Then Francis's blueprints may tell us more than the way in. I'll keep that in mind.")
	core.portrait(user, N.irvin, "This is as far as an old man goes. Do what I couldn't, kid. Stop him.")
	core.me(user, "I will. Thank you, Irvin.")
	core.say(user, N.athena, 1, "We'll split up below and scout every shaft. Neinheart, keep that radar of yours running.")
	common.endScene(user)
end

part.enter["enter_350050300"] = function(user: User, _field: Field)
	if user:questState(S.within) == 2 then
		common.next(user, "zone1")
		return
	end
	if common.state(user) == nil then
		return
	end
	if not common.seen(user, SC.elevator) then
		spawnRiders(user)
		irvinsStory(user)
		core.removeNpc(user, N.irvin)
		common.markSeen(user, SC.elevator)
	end
	user:removeFollowers()
	core.step(user, S.within, true)
	common.next(user, "zone1", U.within)
end

part.hooks.gate = common.plainHooks()

return part
