--!strict
-- The Beast Tamer in Stump Town and on the voyage to Victoria: 59036-59065
local beastTamer = require("lib/beast_tamer")
local direction = require("lib/direction")
local medal = require("lib/beast_tamer_medal")

local stump = {}

local kNotStarted = beastTamer.kNotStarted
local kStarted = beastTamer.kStarted
local kCompleted = beastTamer.kCompleted

local field = {
	stumpTown = beastTamer.field.stumpTown,
	flashback = 866000010,
	koboldPrison = 866000150,
	kingKoboldLair = 866033000,
	ferry = 866000220,
	voltShip = 866000230,
	nautilus = 866000240,
	henesysLanding = 866000390,
	henesys = beastTamer.field.henesys,
}
stump.field = field

local quest = {
	cryingKobold = 59036,
	koboldThreat2 = 59039,
	discoveringDen = 59044,
	denExpedition1 = 59045,
	mama = 59047,
	koboldKnowledge = 59048,
	findingKing = 59049,
	fragrance = 59051,
	kingKnockout = beastTamer.quest.kingKoboldKnockout,
	forReal = beastTamer.quest.kobolds,
	storyOfHeroes = beastTamer.quest.storyOfHeroes,
	getOnBoard = 59063,
	kyrin = 59064,
	toHenesys = beastTamer.quest.toHenesys,
}

local npc = {
	woodrock = beastTamer.npc.woodrock,
	bluffingTom = 9390313,
	mamaTom = 9390315,
	papaTom = 9390318,
	grandmaTom = 9390320,
	ferryVicky = 9390336,
	ferryEka = 9390470,
	kyrin = 9390466,
	shipVicky = 9390473,
	evan = 9390475,
}

local item = {
	woodenClub = 4034050,
	koboldMusk = 2432251,
}

local kingKobold = 9390915

-- 59036 Act 1 EXP, paid by the script since the act cannot run
local cryingKoboldExp = 1993

local keyDone = "1"

stump.kingKoboldEvent = "bt_king_kobold"
stump.kingKobold = {
	mob = kingKobold,
	-- Above the 866033000 floor at y 49
	x = 600,
	y = 0,
	timeLimit = 600,
	leaveSeconds = 30,
}

type Page = { text: string, player: boolean? }

local function say(text: string): Page
	return { text = text }
end

local function me(text: string): Page
	return { text = text, player = true }
end

local function state(user: User, id: number): number
	return user:questState(id)
end

local function pages(speaker: Npc, lines: { Page }, last: number)
	for index = 1, last do
		speaker:sayNext(lines[index].text, { playerSpeaks = lines[index].player })
	end
end

local function offer(speaker: Npc, q: Quest, lines: { Page }): boolean
	if q.state ~= kNotStarted then
		return false
	end
	pages(speaker, lines, #lines - 1)
	if not speaker:askAccept(lines[#lines].text) then
		return false
	end
	if not q:start() then
		speaker:sayOk("You can't take this on right now.")
		return false
	end
	return true
end

local function finish(speaker: Npc, q: Quest, lines: { Page }): boolean
	if q.state ~= kStarted then
		return false
	end
	pages(speaker, lines, #lines - 1)
	speaker:sayOk(lines[#lines].text, { playerSpeaks = lines[#lines].player })
	if not q:complete() then
		speaker:sayOk("Make some room in your inventory first, then talk to me again.")
		return false
	end
	return true
end

type Line = { text: string, speaker: number?, player: boolean? }

local function by(speaker: number, text: string): Line
	return { speaker = speaker, text = text }
end

local function mine(text: string): Line
	return { player = true, text = text }
end

local function cast(user: User, lines: { Line })
	direction.begin(user, { lock = false })
	user:delay(500)
	direction.talk(user, lines)
end

-- q59036e: the act takes 59037's swords, so the club and the EXP are the script's
function stump.cryingKoboldEnd(speaker: Npc, user: User, q: Quest)
	if q.state ~= kStarted then
		return
	end
	if not q:canComplete() then
		speaker:sayOk("Kobolds? Prove it. Hunt #b10 #o9390939##k on the Dark Forest Road and bring me a #b#t4034050##k.")
		return
	end
	speaker:sayNext("A #t4034050#... and you say there were ten of them?")
	speaker:sayOk("Hmph. Maybe Tom isn't making ALL of it up. Don't you dare tell him I said that.")
	if not q:completeWithoutAct() then
		return
	end
	user:exchange({ [item.woodenClub] = -1 })
	user:gainExp(cryingKoboldExp, true)
end

-- q59039s: Woodrock's account of the Spear Kobolds plays in 866000010
function stump.koboldThreat2Start(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("Rotting Kobolds, Bluffing Tom says. Now he claims there are kobolds with SPEARS."),
		say("When I was a boy, my father told me about spear-wielding kobolds... Come, let me tell you."),
	}) then
		user:warp(field.flashback)
	end
end

-- direction_59039 (866000010)
function stump.flashback(user: User)
	if state(user, quest.koboldThreat2) ~= kStarted then
		user:warp(field.stumpTown)
	end
	cast(user, {
		by(npc.woodrock, "Long ago, kobolds with spears raided Stump Town every autumn."),
		by(npc.woodrock, "Their claws were sharp as needles. If they're back, you'd find those claws on them."),
		by(npc.bluffingTom, "See? SEE? I told you so!"),
		mine("Then I'll bring back #b20 #t4034001##k. That'll settle it."),
	})
	direction.finish(user)
	user:warp(field.stumpTown)
end

-- q59044s Discovering the Den, Bluffing Tom
function stump.discoveringDenStart(speaker: Npc, user: User, q: Quest)
	offer(speaker, q, {
		say("Psst! I followed the kobolds after they ran off. I found where they're hiding!"),
		say("There's a den past the Gloomy Forest Path. Go tell #bWoodrock#k. He won't believe me."),
	})
end

-- q59045s Den Expedition 1, Bluffing Tom
function stump.denExpeditionStart(speaker: Npc, user: User, q: Quest)
	offer(speaker, q, {
		say("The kobolds stuff everything they steal into little pouches."),
		say("Get me #b30 #t4034003##k from #m866000130#. That's proof even Woodrock can't argue with!"),
	})
end

-- q59047e Bluffing Tom's Mama, Mama Tom in the Kobold Prison
function stump.mamaEnd(speaker: Npc, user: User, q: Quest)
	finish(speaker, q, {
		say("Oh! Who are you? Did my little Tommy send you?"),
		me("He's been worried sick. Let's get you home, ma'am."),
		say("Bless you. I'll see you back in town, dear."),
	})
end

-- q59048s Kobold Knowledge, Mama Tom in town
function stump.koboldKnowledgeStart(speaker: Npc, user: User, q: Quest)
	offer(speaker, q, {
		say("While they held me, I heard the kobolds talking about their leader: #b#o9390915##k."),
		say("He lives in the deepest part of the cave. Tell #bWoodrock#k, dear."),
	})
end

-- q59049s Finding King Kobold, Woodrock
function stump.findingKingStart(speaker: Npc, user: User, q: Quest)
	offer(speaker, q, {
		say("I owe you and Tom an apology, but that can wait. A King Kobold, you say?"),
		say("Find him in the depths of the #m866000150# and put an end to this."),
	})
end

-- q59051s Kobold Fragrance, Mama Tom: the musk comes with the start
function stump.fragranceStart(speaker: Npc, user: User, q: Quest)
	if not user:hasItem(item.koboldMusk) and not user:canHold(item.koboldMusk) then
		speaker:sayOk("Make room in your #bUse#k inventory first, dear.")
		return
	end
	if offer(speaker, q, {
		say("The fragrance is done! It's made from everything you brought me."),
		say("Use the #b#t2432251##k in your inventory and spray it all over yourself. The kobolds will think you're one of them."),
	}) and not user:hasItem(item.koboldMusk) then
		user:gainItem(item.koboldMusk)
	end
end

-- Mama Tom 9390315's click: the musk again for a 59051 that lost it
function stump.mamaTom(speaker: Npc, user: User)
	if state(user, quest.fragrance) == kStarted and user:questEx(quest.fragrance, "perf") ~= keyDone then
		if not user:hasItem(item.koboldMusk) then
			if not user:canHold(item.koboldMusk) then
				speaker:sayOk("Make room in your #bUse#k inventory first, dear.")
				return
			end
			user:gainItem(item.koboldMusk)
		end
		speaker:sayOk("Use the #b#t2432251##k in your inventory, dear. Don't be shy, spray it all over!")
		return
	end
	speaker:sayOk("Thank you for bringing me home, dear. Tommy hasn't stopped talking about you.")
end

-- consume_2432251 Kobold Musk, speaker Mama Tom
function stump.koboldMusk(speaker: Npc, user: User, used: Item)
	if state(user, quest.fragrance) ~= kStarted then
		if state(user, quest.fragrance) == kCompleted then
			user:removeItem(used.id)
		end
		speaker:sayOk("Better save that smell for when you really need it, dear.")
		return
	end
	if user:questEx(quest.fragrance, "perf") ~= keyDone then
		user:quest(quest.fragrance):setEx("perf", keyDone)
		user:removeItem(used.id)
	end
	speaker:sayOk("Phew! Now you smell exactly like a kobold. Go, before it wears off!")
end

-- q59054s Kobolds...For Real?, Woodrock: the apology and the Sprout Guardian medal
function stump.forRealStart(speaker: Npc, user: User, q: Quest)
	local sprout = beastTamer.medal.sproutGuardian
	local medalQuest = beastTamer.quest.unlockingTheBeast
	if q.state ~= kNotStarted or not medal.roomFor(speaker, user, sprout, medalQuest) then
		return
	end
	if offer(speaker, q, {
		say("King Kobold is gone. The kobolds have scattered back into the woods."),
		say("I called Tom a liar in front of the whole town. I was wrong, and I was wrong about you too."),
		say("You saved Stump Town. Will you accept an old fool's apology?"),
	}) then
		medal.give(user, sprout, medalQuest)
	end
end

-- q59061s The Story of Heroes, Woodrock
function stump.storyOfHeroesStart(speaker: Npc, user: User, q: Quest)
	offer(speaker, q, {
		say("You remind me of the Heroes in the old stories. Five of them, who stood against the Black Mage."),
		say("If you want to learn more, Victoria Island is the place. Ships leave from the #bharbor#k."),
		say("Use the #bportal on the left side of #m866000000##k to get there."),
	})
end

-- q59061e The Story of Heroes, Woodrock
function stump.storyOfHeroesEnd(speaker: Npc, user: User, q: Quest)
	finish(speaker, q, {
		me("There were these really weird people at the harbor, Chief. One of them wants to see me."),
		say("Strangers in Arboren? Be careful, child. Not everyone who smiles at you is a friend."),
	})
end

-- direction_59061 (866000220): Vicky's arrival writes 59061 map
function stump.ferry(user: User)
	if state(user, quest.storyOfHeroes) ~= kStarted or user:questEx(quest.storyOfHeroes, "map") == keyDone then
		return
	end
	user:quest(quest.storyOfHeroes):setEx("map", keyDone)
	cast(user, {
		by(npc.ferryVicky, "Well, well! A kid who talks to animals? You must be the one everybody's gossiping about."),
		mine("Uh... who are you?"),
		by(npc.ferryVicky, "Name's Vicky. My friends and I are heading to Victoria Island. Come find me when you're ready."),
		mine("(Strange people... I should tell Woodrock about this.)"),
	})
	direction.finish(user)
end

-- pt_59063 (866000220 out00): the way onto the ship
function stump.boardPortal(user: User)
	if state(user, quest.getOnBoard) == kStarted then
		user:warp(field.voltShip)
	end
	if state(user, quest.getOnBoard) == kCompleted and state(user, quest.toHenesys) == kNotStarted then
		user:warp(field.nautilus)
	end
	user:message("The ship isn't ready to sail yet.")
end

-- direction_59063 (866000230): the boarding writes 59063 map1
function stump.boarding(user: User)
	if state(user, quest.getOnBoard) ~= kStarted then
		user:warp(state(user, quest.getOnBoard) == kCompleted and field.nautilus or field.ferry)
	end
	if user:questEx(quest.getOnBoard, "map1") ~= keyDone then
		user:quest(quest.getOnBoard):setEx("map1", keyDone)
	end
	cast(user, {
		by(npc.ferryVicky, "All aboard! Don't mind the mess, this ship's seen better days."),
		mine("Whoa, it's moving! Bye, Arboren!"),
		by(npc.ferryVicky, "We'll switch to the Nautilus out at sea. Kyrin's crew will take it from there."),
	})
	direction.finish(user)
	user:warp(field.nautilus)
end

-- q59064s Kyrin of the Nautilus: the story, then the end Kyrin 1090000 would give
function stump.kyrinStart(speaker: Npc, user: User, q: Quest)
	if not offer(speaker, q, {
		say("A Beast Tamer from Arboren? It's not every day we get one of those on the Nautilus."),
		say("The five Heroes? Aran, Evan, Mercedes, Phantom and Luminous. They fought the Black Mage together."),
		say("Evan is in #bHenesys#k these days. Want me to tell you more?"),
	}) then
		return
	end
	if q:canComplete() and q:complete() then
		speaker:sayOk("That's all I know. Your friends over there are headed to Henesys, so go talk to them.")
	end
end

-- Kyrin 9390466 on the ship: ends 59063 / 59064, whose end NPC 1090000 is not here
function stump.kyrin(speaker: Npc, user: User)
	local board = user:quest(quest.getOnBoard)
	if board.state == kStarted then
		if board:canComplete() and board:complete() then
			speaker:sayOk("Welcome aboard! I'm Kyrin, captain of the Nautilus. Make yourself at home.")
		else
			speaker:sayOk("Look around the ship first. Vicky's crew is still settling in.")
		end
		return
	end
	local story = user:quest(quest.kyrin)
	if story.state == kStarted then
		if story:canComplete() and story:complete() then
			speaker:sayOk("Go on, your friends are headed to Henesys. Talk to them.")
		end
		return
	end
	if story.state == kNotStarted and board.state == kCompleted then
		stump.kyrinStart(speaker, user, story)
		return
	end
	if story.state == kCompleted and state(user, quest.toHenesys) == kNotStarted then
		speaker:sayOk("Vicky is waiting for you. She'll get you to Henesys.")
		return
	end
	if speaker:askYesNo("Would you like a lift back to the #bArboren Ferry#k?") then
		user:warp(field.ferry)
	end
end

-- q59065s To Henesys, Vicky on the ship
function stump.toHenesysStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("Henesys, huh? Lucky you, that's exactly where we're going."),
		say("Hold on tight. Next stop, Victoria Island!"),
	}) then
		user:warp(field.henesysLanding)
	end
end

-- q59065e (866000390, field): the landing; Evan shows while 59065 is open
function stump.henesysLanding(user: User)
	if state(user, quest.toHenesys) ~= kStarted then
		user:warp(field.henesys)
	end
	cast(user, {
		by(npc.shipVicky, "Here we are, Henesys! We've got business of our own, so this is goodbye. For now."),
		mine("Thanks, Vicky! Now... where do I find Evan?"),
		by(npc.evan, "Did somebody say my name?"),
	})
	direction.finish(user)
end

-- q59065e (quest): Evan's end, then on into Henesys
function stump.toHenesysEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("You're looking for me? A Beast Tamer, all the way from Arboren... That's a first."),
		me("I want to become a hero, just like you!"),
		say("Ha! Then let's start by showing you around Henesys."),
	}) then
		user:warp(field.henesys)
	end
end

-- pt1_866000150: the barrier deeper in the cave, open for 59052 only
function stump.prisonPortal(user: User)
	if state(user, quest.kingKnockout) == kStarted then
		user:createInstance(stump.kingKoboldEvent, field.kingKoboldLair)
	end
	if state(user, quest.findingKing) == kStarted and user:questEx(quest.findingKing, "met") ~= keyDone then
		user:quest(quest.findingKing):setEx("met", keyDone)
	end
	user:message("A mysterious barrier blocks the way deeper into the cave.")
end

-- enter_866033000: the lair exists only as the King Kobold copy
function stump.lairEnter(user: User)
	if user.instanceId == 0 then
		user:warp(field.koboldPrison)
	end
end

-- pt0_866033000
function stump.lairExit(user: User)
	user:warp(field.koboldPrison)
end

-- pt_shamanskill / say_n9390470: Eka's word at the ferry
function stump.ferryEka(speaker: Npc)
	speaker:sayOk("Leaving Arboren already? Hmph. Use #bHomeward Bound#k whenever you miss Stump Town.")
end

return stump
