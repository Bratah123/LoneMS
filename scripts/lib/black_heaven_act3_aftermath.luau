--!strict
local core = require("lib/black_heaven_core")
local common = require("lib/black_heaven_act3_common")

local F = common.field
local N = common.npc
local Q = common.quest
local S = common.step
local U = common.units
local K = common.scene

local part = {
	enter = {} :: { [string]: (User, Field) -> () },
	portal = {} :: { [string]: (User, Portal) -> () },
	hooks = {} :: { [string]: core.Hooks },
}

local pilothouseFloorY = 26
local farewellFloorY = -118
local smallShipFloorY = -159
local selfDestructMs = 5000
local boomMs = 4500
local cygnusJurors = { 1540458, 1540462, 1540463 }
local resistanceJurors = { 1540459, 1540464, 1540465 }
local deckSoldier = 1540458
local deckSoldierTwo = 1540461
local gossipKey = "gossip"
local gossipTwoKey = "gossip2"

part.enter["enter_350033100"] = function(user: User, _field: Field)
	if common.seen(user, K.quietDeck) then
		user:message("Neinheart has called everyone to the pilothouse. It's to the west.")
		return
	end
	common.talk(user)
	core.me(user, "Four hours... and not a word from Checky, Belle or Brighton.")
	core.me(user, "The soldiers on deck won't even look at me.")
	common.done(user)
	common.markSeen(user, K.quietDeck)
	user:message("Neinheart has called everyone to the pilothouse. It's to the west.")
end

local function gossip(key: string, speaker: number, text: string): (User, Portal) -> ()
	return function(user: User, _portal: Portal)
		if user.fieldId ~= F.aboveDeckNight or common.flagOf(common.state(user), key) then
			return
		end
		user:signalInstance(gossipKey, key)
		common.talk(user)
		core.plain(user, speaker, text)
		common.done(user)
	end
end

part.portal["350033100_col"] = gossip(gossipKey, deckSoldier, "Did you hear? The whole flank detachment... gone. Not a single airship came back.")
part.portal["350033100_col2"] = gossip(gossipTwoKey, deckSoldierTwo, "They're saying someone told Gelimer the plan. Someone aboard this ship.")

part.portal["350033100_west"] = function(user: User, _portal: Portal)
	core.go(user, F.quarrel)
end

local function spawnCouncil(user: User)
	core.spawnNpc(user, N.cygnus, -220, pilothouseFloorY)
	core.spawnNpc(user, N.neinheart, -100, pilothouseFloorY)
	core.spawnNpc(user, N.claudine, 160, pilothouseFloorY, true)
	core.spawnNpc(user, N.athena, 280, pilothouseFloorY, true)
end

part.enter["enter_350033200"] = function(user: User, _field: Field)
	spawnCouncil(user)
	common.talk(user)
	core.say(user, N.neinheart, 1, "Four hours, and no signal from the flank detachment. We have to assume the worst.")
	core.say(user, N.claudine, 3, "Don't you dare. They're alive. Belle and Brighton are tougher than any of you know.")
	core.say(user, N.neinheart, 0, "Black Heaven is turning toward us. If we stay within range of its guns, we lose the Lumiere as well.")
	core.say(user, N.cygnus, 1, "...We withdraw. Take us out of range.")
	core.say(user, N.claudine, 4, "Withdraw? Gelimer knew exactly where we would strike. Somebody told him!")
	if common.freedFrancis(user) then
		core.say(user, N.claudine, 4, "And who opened Francis's cell right before he vanished? You did!")
	else
		core.say(user, N.claudine, 4, "And who walked away and left Francis with a single guard? You did!")
	end
	core.say(user, N.athena, 1, "Claudine, that's enough.")
	core.say(user, N.neinheart, 0, "No. An accusation this serious must be settled properly. We will hold a hearing, here and now.")
	core.say(user, N.cygnus, 1, "I'm sorry. Will you answer our questions honestly?")
	common.done(user)
	core.go(user, F.hearing)
end

local function jurors(user: User, action: string)
	for _, templateId in cygnusJurors do
		common.npcAction(user, templateId, action)
	end
	for _, templateId in resistanceJurors do
		common.npcAction(user, templateId, action)
	end
end

local function spawnJurors(user: User)
	for index, templateId in cygnusJurors do
		core.spawnNpc(user, templateId, -620 + (index - 1) * 70, pilothouseFloorY)
	end
	for index, templateId in resistanceJurors do
		core.spawnNpc(user, templateId, 620 - (index - 1) * 70, pilothouseFloorY, true)
	end
end

type Question = {
	speaker: number,
	face: number,
	text: string,
	options: { string },
	passed: { speaker: number, face: number, text: string },
	failed: { { speaker: number, face: number, text: string } },
}

local questions: { Question } = {
	{
		speaker = N.cygnus,
		face = 0,
		text = "During the attack, did you go to the cell where Francis was being held?",
		options = { "Yes.", "No.", "I don't recall." },
		passed = { speaker = N.cygnus, face = 0, text = "Thank you for telling the truth." },
		failed = {
			{ speaker = N.neinheart, face = 1, text = "Soldiers saw you there. Please do not lie to this hearing." },
			{ speaker = N.claudine, face = 4, text = "You don't RECALL? Shameless!" },
		},
	},
	{
		speaker = N.neinheart,
		face = 0,
		text = "Francis is a commander of the Black Wings. Why did you care at all whether he lived?",
		options = { "Even an enemy's life is worth saving.", "A dead man can't tell us anything." },
		passed = { speaker = N.cygnus, face = 0, text = "...I would have hoped for nothing less." },
		failed = {
			{ speaker = N.cygnus, face = 1, text = "Is that truly all his life was worth to you?" },
		},
	},
	{
		speaker = N.claudine,
		face = 3,
		text = "Then you left the cell and ran off to the pilothouse. Why?",
		options = {
			"I had no choice. The situation was dire.",
			"I never thought the guard would fail.",
			"Francis promised he wouldn't run.",
		},
		passed = { speaker = N.athena, face = 0, text = "The ship was listing hard. If no one had reached the wheel, we'd all have gone down." },
		failed = {
			{ speaker = N.claudine, face = 4, text = "So now you're blaming one of our own soldiers?" },
			{ speaker = N.neinheart, face = 1, text = "You trusted the word of a Black Wing commander?" },
		},
	},
	{
		speaker = N.neinheart,
		face = 0,
		text = "Could Francis have told Gelimer our plan?",
		options = { "Impossible.", "Francis would never do that.", "I hadn't thought of that." },
		passed = {
			speaker = N.neinheart,
			face = 0,
			text = "Agreed. He was in our custody from the day he gave us the blueprints until the attack. He had no way to send word.",
		},
		failed = {
			{ speaker = N.claudine, face = 4, text = "You're defending him? Whose side are you on?" },
			{ speaker = N.neinheart, face = 1, text = "Then you are in no position to answer for it." },
		},
	},
	{
		speaker = N.cygnus,
		face = 0,
		text = "Is there anything you wish to say before the hearing ends?",
		options = { "I made mistakes, and I own them.", "Appeal to their feelings.", "Lay out the facts, coldly." },
		passed = { speaker = N.cygnus, face = 1, text = "...Thank you. That cannot have been easy to say." },
		failed = {
			{ speaker = N.neinheart, face = 1, text = "Feelings will not bring the detachment back." },
			{ speaker = N.claudine, face = 4, text = "Facts? Our friends are out there, and you're giving us FACTS?" },
		},
	},
}

local function ask(user: User, question: Question): boolean
	local pick = core.choice(user, question.speaker, question.face, question.text, question.options)
	if pick == 0 then
		jurors(user, "true")
		core.say(user, question.passed.speaker, question.passed.face, question.passed.text)
		return true
	end
	jurors(user, "false")
	local reaction = question.failed[pick] or question.failed[1]
	core.say(user, reaction.speaker, reaction.face, reaction.text)
	return false
end

local function runHearing(user: User): boolean
	for _, question in questions do
		if not ask(user, question) then
			return false
		end
	end
	return true
end

part.enter["enter_350033201"] = function(user: User, _field: Field)
	spawnCouncil(user)
	spawnJurors(user)
	common.talk(user)
	core.say(user, N.neinheart, 0, "This hearing will decide whether you betrayed the Alliance. Answer plainly.")
	while not runHearing(user) do
		core.say(user, N.cygnus, 1, "This is going nowhere. Let us begin again, from the first question.")
	end
	core.say(user, N.neinheart, 0, "The hearing finds no proof that you betrayed us.")
	core.say(user, N.neinheart, 1, "But an entire detachment is lost, and the soldiers need someone to answer for it.")
	core.say(user, N.cygnus, 1, "Until this is settled... you are confined to your quarters. I'm so sorry.")
	core.portrait(user, N.cygnusSoldierTwo, "It's the Resistance's fault! They're the ones who trusted Francis's blueprints!")
	core.portrait(user, N.resistanceSoldier, "Say that again, knight! Our people are the ones who didn't come back!")
	common.done(user)
	common.cutscene(user)
	jurors(user, "angry")
	user:delay(1500)
	common.npcAction(user, N.athena, "attack")
	common.sound(user, "explosion10")
	user:tremble(true, 0, 2)
	user:delay(1200)
	common.done(user)
	common.talk(user)
	core.say(user, N.athena, 2, "ENOUGH! Black Heaven is out there, and you're tearing at each other's throats?")
	core.me(user, "...Athena is right. This started with me. I'll leave the Lumiere, so the Alliance can stand together again.")
	core.say(user, N.cygnus, 1, "...If that is what you wish. A small ship will take you wherever you need to go.")
	common.done(user)
	core.go(user, F.farewell)
end

part.enter["enter_350033202"] = function(user: User, _field: Field)
	common.talk(user)
	if common.isResistance(user) then
		core.spawnNpc(user, N.claudine, -500, farewellFloorY, true)
		core.say(user, N.claudine, 1, "Hey. Wait.")
		core.say(user, N.claudine, 2, "I said things in there I shouldn't have. You're one of us. You always were.")
		core.say(user, N.claudine, 0, "Go home to Edelstein. Rest. When we find out what happened to Belle and Brighton, you'll be the first to know.")
	else
		core.spawnNpc(user, N.cygnus, -500, farewellFloorY, true)
		core.say(user, N.cygnus, 1, "I couldn't protect you in there. Some Empress I am.")
		core.say(user, N.cygnus, 0, "I know you did nothing wrong. When this is over, the Lumiere will be waiting for you.")
		core.say(user, N.cygnus, 0, "Please, stay safe.")
	end
	common.done(user)
	core.go(user, F.smallShip)
end

local function hideLayer(quest: Quest)
	if quest.state ~= 2 then
		quest:completeWithoutAct()
	end
end

local function showLayer(quest: Quest)
	if quest.state ~= 1 then
		quest:reset()
	end
end

local function finishTheAct(user: User)
	if user:questState(core.actQuest(common.number)) ~= 2 then
		if user:questState(S.cleared) ~= 2 then
			core.exp(user, U.cleared)
		end
		core.finishAct(user, common.number, S.cleared)
	end
	core.go(user, core.hub)
end

part.enter["enter_350033203"] = function(user: User, _field: Field)
	local westbound = user:quest(Q.shipLayer)
	local eastbound = user:quest(Q.shipLayerTwo)
	hideLayer(eastbound)
	showLayer(westbound)
	core.spawnNpc(user, N.cygnusSoldierTwo, 120, smallShipFloorY, true)
	common.talk(user)
	core.portrait(user, N.cygnusSoldierTwo, "I'll be your escort as far as Edelstein. It's a long way, so make yourself comfortable.")
	core.portrait(user, N.cygnusSoldierTwo, "...Can I ask you something?")
	common.askSelf(user, "\"If you could go back to that cell, would you save Francis again?\"", {
		"Yes. I would.",
		"I don't know anymore.",
	})
	core.portrait(user, N.cygnusSoldierTwo, "Heh. Heheheh... HAHAHAHA!")
	common.done(user)
	core.removeNpc(user, N.cygnusSoldierTwo)
	core.spawnNpc(user, N.francis, 120, smallShipFloorY, true)
	common.npcAction(user, N.francis, "laugh")
	common.talk(user)
	core.say(user, N.francis, 1, "Surprise! It's me! Well, a puppet of me. The real me is somewhere much, much safer.")
	core.say(user, N.francis, 0, "Listen, I had nothing to do with Gelimer's little trap. I'd never help that lunatic. He tried to have me killed!")
	core.say(user, N.francis, 0, "So here's a thank-you for not letting me roast: whatever is in Black Heaven's power chamber, Gelimer guards it with his life. Hit that, and his ship falls.")
	core.say(user, N.francis, 1, "Oh, and this puppet will explode in five seconds. Toodles!")
	local pick = common.askSelf(user, "The puppet is grinning at you.", {
		"Hit it.",
		"Hit it hard.",
		"Hit it as hard as you can.",
	})
	common.done(user)
	common.cutscene(user)
	if pick == 0 then
		common.npcAction(user, N.francis, "hit")
	else
		common.npcAction(user, N.francis, "hit2")
	end
	common.sound(user, `slap{pick + 1}`)
	user:delay(selfDestructMs)
	common.npcAction(user, N.francis, "boom")
	user:delay(boomMs)
	common.sound(user, "explosion1")
	user:tremble(true, 0, 4)
	core.removeNpc(user, N.francis)
	common.done(user)
	hideLayer(westbound)
	showLayer(eastbound)
	common.talk(user)
	core.me(user, "...Of all the puppets in the world.")
	core.me(user, "Gelimer's power chamber. I'll need help to reach it. Edelstein's Scrapyard is a good place to start.")
	common.done(user)
	finishTheAct(user)
end

part.hooks.aftermath = {
	onSignal = function(instance: Instance, name: string, _characterId: number, a: any, _b: any, _c: any, _d: any)
		if name == gossipKey and (a == gossipKey or a == gossipTwoKey) then
			instance.state[a] = true
		end
	end,
}

return part
