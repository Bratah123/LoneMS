--!strict
-- The Beast Tamer's Tournament of Heroes 59170-59179
local direction = require("lib/direction")

local tournament = {}

tournament.kNotStarted = 0
tournament.kStarted = 1
tournament.kCompleted = 2

tournament.kSharedInstance = 0

tournament.quest = {
	invitation = 59170,
	bigShow = 59175,
	quarterfinal = 59176,
	semifinal = 59177,
	final = 59178,
	elementUnknown = 59179,
	-- The next arc's first quest, autoStarted by Neinheart in Ereve
	nextArc = 59190,
}

tournament.field = {
	ereve = 130000000,
	hall = 866010400,
	waitingRoom = 866010450,
	contestants = 866010452,
	semifinalNews = 866010453,
	warning = 866010454,
	ambush = 866010455,
	quarterfinalAfter = 866010460,
	semifinalAfter = 866010470,
	finalAfter = 866010480,
}

tournament.npc = {
	stalinko = 9390422,
	announcer = 9390474,
	neinheart = 9390464,
	vicky = 9390407,
	croak = 9390408,
	johnny = 9390409,
	bigHeadward = 9390410,
	elementUnknown = 9390416,
	arkarium = 9390417,
	phantom = 9390393,
	arby = 9390381,
	fort = 9390382,
	lai = 9390383,
	eka = 9390384,
}

tournament.event = "bt_tournament"

-- The round arenas of bt_tournament, in round order
tournament.arenaFields = { 866500000, 866501000, 866502000 }

local quests = tournament.quest
local fields = tournament.field
local npcs = tournament.npc

export type Round = {
	quest: number,
	arena: number,
	boss: number,
	aftermath: number,
	intro: { direction.Line },
}

local function me(text: string): direction.Line
	return { text = text, player = true }
end

local function as(speaker: number, text: string): direction.Line
	return { text = text, speaker = speaker }
end

-- The three rounds in order; the boss stands east of sp on the floor at y 82
local rounds: { Round } = {
	{
		quest = quests.quarterfinal,
		arena = tournament.arenaFields[1],
		boss = 9390910,
		aftermath = fields.quarterfinalAfter,
		intro = {
			as(npcs.stalinko, "LADIES AND GENTLEMEN! The quarterfinal! In this corner, the rookie with a zoo for a backpack!"),
			as(npcs.johnny, "Heh. I will not lose to a kid and her pets."),
			as(npcs.lai, "Pets?! Okay, now it's personal."),
			as(npcs.stalinko, "FIGHT!"),
		},
	},
	{
		quest = quests.semifinal,
		arena = tournament.arenaFields[2],
		boss = 9390909,
		aftermath = fields.semifinalAfter,
		intro = {
			as(npcs.stalinko, "The SEMIFINAL! Our mystery challenger, the one, the only... Vicky!"),
			as(npcs.vicky, "(This oughtta fool everybody!) Ahem. Prepare to lose, little girl!"),
			me("Wait... I know that voice."),
			as(npcs.stalinko, "FIGHT!"),
		},
	},
	{
		quest = quests.final,
		arena = tournament.arenaFields[3],
		boss = 9390911,
		aftermath = fields.finalAfter,
		intro = {
			as(npcs.stalinko, "THE FINAL! The rookie sensation versus the man nobody knows anything about. Element Unknown!"),
			as(npcs.elementUnknown, "Get lost, if you value your life."),
			as(npcs.eka, "Neinheart was right. Something is off about this guy."),
			as(npcs.stalinko, "FIGHT!"),
		},
	},
}

tournament.rounds = rounds

tournament.roundRule = {
	timeLimit = 5 * 60,
	bossX = 300,
	bossY = 82,
	wonSeconds = 3,
	wonTimer = "won",
}

local rule = tournament.roundRule

local function roundOf(questId: number): Round?
	for _, round in tournament.rounds do
		if round.quest == questId then
			return round
		end
	end
	return nil
end

local function roundAt(fieldId: number): Round?
	for _, round in tournament.rounds do
		if round.arena == fieldId then
			return round
		end
	end
	return nil
end

local function say(npc: Npc, lines: { direction.Line })
	for index, line in lines do
		local who = if line.speaker ~= nil then npc:speaker(line.speaker) else npc
		local options = { playerSpeaks = line.player }
		if index == #lines then
			who:sayOk(line.text, options)
		else
			who:sayNext(line.text, options)
		end
	end
end

local offers: { [number]: { pages: { string }, accept: string } } = {
	[quests.bigShow] = {
		pages = {
			"Welcome, welcome, WELCOME to the Tournament of Heroes! The biggest brawl in all of Maple World!",
			"The contestants are warming up in the waiting room. Let me introduce you to the competition!",
		},
		accept = "Are you ready to meet your rivals?",
	},
	[quests.quarterfinal] = {
		pages = { "The QUARTERFINAL is about to begin! Your opponent is the tough-as-nails #bJohnny#k!" },
		accept = "Step into the arena? You'll have #b5 minutes#k to win.",
	},
	[quests.semifinal] = {
		pages = { "What a performance! Now for the SEMIFINAL, against our mystery challenger!" },
		accept = "Step into the arena? You'll have #b5 minutes#k to win.",
	},
	[quests.final] = {
		pages = { "This is it, the GRAND FINAL! Your opponent: the mysterious #bElement Unknown#k!" },
		accept = "Step into the arena? You'll have #b5 minutes#k to win.",
	},
}

local function enterArena(user: User, round: Round)
	user:createInstance(tournament.event, round.arena)
end

-- q59175s-q59178s and Stalinko: the talk, then the waiting room or the arena
function tournament.start(npc: Npc, user: User, quest: Quest)
	if quest.state ~= tournament.kNotStarted then
		return
	end
	local offer = offers[quest.id]
	if offer == nil then
		return
	end
	for _, page in offer.pages do
		npc:sayNext(page)
	end
	if not npc:askAccept(offer.accept) then
		npc:sayOk("Come back when you've got your game face on!")
		return
	end
	if not quest:start() then
		return
	end
	if quest.id == quests.bigShow then
		if quest:complete() then
			user:warp(fields.contestants)
		end
		return
	end
	local round = roundOf(quest.id)
	if round ~= nil then
		enterArena(user, round)
	end
end

-- Stalinko (9390422): the next round, a retry, or a won round's aftermath
function tournament.stalinko(npc: Npc, user: User)
	if user.instanceId ~= tournament.kSharedInstance then
		npc:sayOk("No talking to the announcer during a match! The crowd wants ACTION!")
		return
	end
	local bigShow = user:quest(quests.bigShow)
	if bigShow.state == tournament.kStarted then
		if bigShow:complete() then
			user:warp(fields.contestants)
		end
		npc:sayOk("Hold on, the paperwork isn't done yet. Talk to me again in a moment!")
		return
	end
	if bigShow.state == tournament.kNotStarted then
		if bigShow:canStart(npc.id) then
			tournament.start(npc, user, bigShow)
		else
			npc:sayOk("Contestants only past this point! Got a ticket?")
		end
		return
	end
	for _, round in tournament.rounds do
		local quest = user:quest(round.quest)
		if quest.state == tournament.kStarted then
			if quest:canComplete() then
				npc:sayNext("What a match! Let's see the replay!")
				user:warp(round.aftermath)
			end
			if npc:askYesNo("Your match isn't over yet! Head back into the arena?") then
				enterArena(user, round)
			end
			npc:sayOk("Take a breather. The arena will wait.")
			return
		end
		if quest.state == tournament.kNotStarted then
			if quest:canStart(npc.id) then
				tournament.start(npc, user, quest)
			elseif round.quest == quests.final and user:questState(quests.elementUnknown) ~= tournament.kCompleted then
				npc:sayOk("Sir Neinheart was looking for you. Better talk to him before the final!")
			else
				npc:sayOk("Rest up, champ. The next match starts soon!")
			end
			return
		end
	end
	npc:sayOk("What a tournament! They'll be talking about this one for YEARS!")
end

-- 59179 at Neinheart: his warning before the final
local warningLines = {
	as(npcs.neinheart, "Triple Volt in a tournament of heroes is no coincidence. Someone wants the heroes gathered in one place."),
	as(npcs.neinheart, "Element Unknown worries me more. Nobody knows where he came from. Keep your guard up in the final."),
	me("Got it. I'll be careful."),
}

local function grantWarning(user: User, npcId: number): boolean
	local warning = user:quest(quests.elementUnknown)
	if warning.state == tournament.kNotStarted then
		if not warning:canStart(npcId) or not warning:start(npcId) then
			return false
		end
	end
	if warning.state == tournament.kStarted then
		return warning:complete(npcId)
	end
	return false
end

-- Neinheart (9390464): 59179 when the scene in 866010454 did not give it
function tournament.neinheart(npc: Npc, user: User)
	local warning = user:quest(quests.elementUnknown)
	local open = warning.state == tournament.kStarted or (warning.state == tournament.kNotStarted and warning:canStart(npc.id))
	if not open then
		npc:sayOk("Win your matches, but keep your eyes open. Something about this tournament feels wrong.")
		return
	end
	say(npc, warningLines)
	grantWarning(user, npc.id)
end

-- direction_59170: the hall's welcome once, which ends 59170 and opens 59175
function tournament.hallWelcome(user: User)
	local invitation = user:quest(quests.invitation)
	if invitation.state ~= tournament.kStarted then
		return
	end
	direction.begin(user, { lock = false })
	direction.talk(user, {
		as(npcs.stalinko, "A NEW CHALLENGER APPROACHES! Welcome to the Tournament of Heroes!"),
		as(npcs.neinheart, "So you came. The Empress asked me to keep an eye on this tournament. Something about it bothers me."),
		as(npcs.arby, "A tournament! Can I fight too? Can I? Can I?"),
		as(npcs.neinheart, "Register with #bStalinko#k. I will be close by."),
	})
	direction.finish(user)
	invitation:complete()
end

-- item_2432252: the ticket to the hall, from 59170 until the final is won
function tournament.useTicket(npc: Npc, user: User)
	local open = user:questState(quests.invitation) ~= tournament.kNotStarted and user:questState(quests.final) ~= tournament.kCompleted
	if not open then
		npc:sayOk("(A Tournament of Heroes ticket. The tournament is over.)", { playerSpeaks = true })
		return
	end
	if user.instanceId ~= tournament.kSharedInstance then
		npc:sayOk("(You can't use the ticket in the middle of a match.)", { playerSpeaks = true })
		return
	end
	if npc:askYesNo("(A ticket to the #bTournament of Heroes#k. Go to the tournament hall now?)", { playerSpeaks = true }) then
		user:warp(fields.hall)
	end
end

-- direction_8665xx000: the round's intro and its boss, once per copy
function tournament.arena(user: User, field: Field)
	local round = roundAt(field.id)
	if round == nil or user.instanceId == tournament.kSharedInstance then
		user:warp(fields.waitingRoom)
	else
		local quest = user:quest(round.quest)
		if quest.state ~= tournament.kStarted or quest:canComplete() or field:mobCount(round.boss) > 0 then
			return
		end
		direction.begin(user, { lock = false })
		direction.talk(user, round.intro)
		direction.finish(user)
		if field:mobCount(round.boss) == 0 then
			field:spawnMobs(round.boss, rule.bossX, rule.bossY)
		end
	end
end

-- bt_tournament onMobDie: the round's boss down, the aftermath shortly after
function tournament.arenaMobDied(instance: Instance, templateId: number, fieldId: number)
	local round = roundAt(fieldId)
	if round == nil or templateId ~= round.boss or instance.state.won ~= nil then
		return
	end
	instance.state.won = fieldId
	instance:setTimer(rule.wonTimer, rule.wonSeconds)
end

function tournament.arenaTimer(instance: Instance, name: string)
	if name ~= rule.wonTimer then
		return
	end
	local won = instance.state.won
	local round = if type(won) == "number" then roundAt(won) else nil
	instance:warpAll(if round ~= nil then round.aftermath else fields.waitingRoom)
end

type Scene = {
	-- Done, or done when this scene completes it
	after: number,
	-- Still not started, so the scene plays once
	before: number,
	lines: { direction.Line },
	grant: ((user: User) -> ())?,
	next: number,
}

local scenes: { [number]: Scene } = {
	[fields.contestants] = {
		after = quests.bigShow,
		before = quests.quarterfinal,
		lines = {
			as(npcs.announcer, "Let's meet the contestants! The unstoppable #bJohnny#k! The ribbiting #bCroak#k! The mysterious #bVicky#k!"),
			as(npcs.croak, "I'll show you what I'm made of!"),
			as(npcs.announcer, "And the strongest of them all, the one nobody knows... #bElement Unknown#k!"),
			as(npcs.elementUnknown, "Buzz off."),
			as(npcs.neinheart, "Be careful. Talk to Stalinko when you are ready for your first match."),
		},
		next = fields.waitingRoom,
	},
	[fields.quarterfinalAfter] = {
		after = quests.quarterfinal,
		before = quests.semifinal,
		lines = {
			as(npcs.johnny, "Impossible... I trained for years!"),
			as(npcs.stalinko, "JOHNNY IS DOWN! Our rookie moves on to the SEMIFINAL!"),
			as(npcs.fort, "...We won? We won!"),
		},
		next = fields.semifinalNews,
	},
	[fields.semifinalNews] = {
		after = quests.quarterfinal,
		before = quests.semifinal,
		lines = {
			as(npcs.announcer, "Next up, the SEMIFINAL! Against the masked mystery challenger... VICKY!"),
			as(npcs.eka, "Vicky? Like, Triple Volt Vicky? That can't be a coincidence."),
			me("Let's find out. Back to the waiting room!"),
		},
		next = fields.waitingRoom,
	},
	[fields.semifinalAfter] = {
		after = quests.semifinal,
		before = quests.final,
		lines = {
			as(npcs.vicky, "Argh! My disguise! You haven't seen the last of Triple Volt!"),
			me("I knew it! Triple Volt again!"),
			as(npcs.stalinko, "What a twist! On to the GRAND FINAL!"),
		},
		next = fields.warning,
	},
	[fields.warning] = {
		after = quests.semifinal,
		before = quests.final,
		lines = warningLines,
		grant = function(user: User)
			grantWarning(user, npcs.neinheart)
		end,
		next = fields.waitingRoom,
	},
	[fields.finalAfter] = {
		after = quests.final,
		before = quests.nextArc,
		lines = {
			as(npcs.elementUnknown, "Enough games."),
			me("Your voice... You're not a contestant at all!"),
			as(npcs.stalinko, "Uh... folks, this was NOT in the program!"),
		},
		next = fields.ambush,
	},
	[fields.ambush] = {
		after = quests.final,
		before = quests.nextArc,
		lines = {
			as(npcs.arkarium, "Heroes, all gathered in one arena, exactly as I planned. Your power belongs to the Black Mage now."),
			as(npcs.neinheart, "Arkarium! Everyone, get out of the arena!"),
			as(npcs.phantom, "No time to argue, kid. Grab my hand and hold on to your animals!"),
			as(npcs.lai, "Who is THIS guy?!"),
		},
		next = fields.ereve,
	},
}

-- direction_8660104xx: the aftermath and waiting-room scenes, each once
function tournament.scene(user: User, fieldId: number)
	local scene = scenes[fieldId]
	if scene == nil then
		user:warp(fields.waitingRoom)
	else
		local done = user:quest(scene.after)
		if done.state == tournament.kStarted and done:canComplete() then
			done:complete()
		end
		local plays = done.state == tournament.kCompleted and user:questState(scene.before) == tournament.kNotStarted
		if plays then
			direction.begin(user, { lock = false })
			direction.talk(user, scene.lines)
			direction.finish(user)
			if scene.grant ~= nil then
				scene.grant(user)
			end
			user:warp(scene.next)
		else
			user:warp(fields.waitingRoom)
		end
	end
end

-- pt_battleout01 and npc_battleout01: the arenas back to the waiting room
function tournament.leaveArena(user: User)
	user:warp(fields.waitingRoom)
end

-- animabattle_out: the hall's west door to Ereve
function tournament.leaveHall(user: User)
	user:warp(fields.ereve)
end

-- animabattle_out2: the hall's east door to the contestants' waiting room
function tournament.enterWaitingRoom(user: User)
	if user:questState(quests.bigShow) ~= tournament.kCompleted then
		user:message("Contestants only. Register with Stalinko first.")
		return
	end
	user:warp(fields.waitingRoom, "west00")
end

return tournament
