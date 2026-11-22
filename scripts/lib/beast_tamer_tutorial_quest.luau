--!strict
-- The quest and NPC scripts of the Beast Tamer tutorial, 59000-59019
local beastTamer = require("lib/beast_tamer")
local questTalk = require("lib/quest_talk")
local tutorial = require("lib/beast_tamer_tutorial")

local quests = {}

local field = tutorial.field
local offer = tutorial.offer
local finish = tutorial.finish
local say = tutorial.say
local me = tutorial.me
local ids = tutorial.quest

-- The pages of the steps whose scripts only talk
local talk: { [number]: questTalk.Sides<{ questTalk.Page }, { questTalk.Page }> } = {}

-- The start script of a step that only talks
function quests.start(speaker: Npc, _user: User, quest: Quest)
	offer(speaker, quest, questTalk.startOf(talk, quest.id))
end

-- The end script of a step that only talks
function quests.finish(speaker: Npc, _user: User, quest: Quest)
	finish(speaker, quest, questTalk.finishOf(talk, quest.id))
end

local catBell = 4034005

-- GetLevelUpGain: every level grants kLevelUpAp, and creation grants none
local kLevelUpAp = 5

-- Wolves and the trap give no EXP, yet 59006 opens on reaching level 2
local wolfFightLevel = 2

-- 59000 The Town Prankster, Granny Rosanna
talk[ids.prankster] = {
	start = {
		say("Ms. Hilga is fuming! What did you do to her laundry this time?"),
		me("Nothing! ...Just a few frogs. Little ones."),
		say("Heroes admit when they're wrong. Go apologize to #bMs. Hilga#k, right now."),
	},
	finish = {
		me("I'm sorry about the frogs, Ms. Hilga."),
		say("Hmph. Well, at least you said it. Apology accepted."),
	},
}

-- 59001 Crybaby, Ms. Hilga to Bran
talk[ids.crybaby] = {
	start = {
		say("You know who's still crying? #bBran#k. Your little prank scared him half to death."),
		say("Go and say sorry to him too. Heroes do that, don't they?"),
	},
	finish = {
		me("Sorry, Bran. I didn't mean to make you cry."),
		say("*sniff* ...Fine. But you're still not a hero."),
	},
}

-- 59002 Brave Like a Hero, Bran
talk[ids.brave] = {
	start = {
		me("What do I have to do to prove I'm hero material?"),
		say("Even the grown-ups stay out of #bWolf Forest#k, east of town. A real hero would go there."),
		say("Bet you're too scared!"),
	},
}

function quests.braveEnd(speaker: Npc, user: User, q: Quest)
	finish(speaker:speaker(tutorial.npc.bran), q, {
		me("Ha! Wolf Forest is no big deal. Bran's gonna eat his words."),
	})
end

-- 59003 Save the Cat 1, Arby in the trap
function quests.saveCat1Start(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("Mrrrow! Hey, you! Yes, you! Get me out of this trap!"),
		say("Press #bCtrl#k to attack it. Smash it to bits!"),
	}) then
		tutorial.spawnCatTrap(user)
	end
end

function quests.saveCat1End(speaker: Npc, user: User, q: Quest)
	if not user:hasItem(catBell) and not user:canHold(catBell) then
		speaker:sayOk("Make room in your #bEtc#k inventory first. I've got something for you to hold.")
		return
	end
	if not finish(speaker, q, {
		say("Phew, free at last! But... oh no. My bell!"),
		say("I found it caught in a branch over there. Here, hold on to it for me."),
	}) then
		return
	end
	if not user:hasItem(catBell) then
		user:gainItem(catBell)
	end
	tutorial.advance(user)
end

-- 59004 Save the Cat 2, Arby 9390300
function quests.saveCat2Start(speaker: Npc, user: User, q: Quest)
	if not user:hasItem(catBell) and not user:canHold(catBell) then
		speaker:sayOk("Make room in your #bEtc#k inventory first.")
		return
	end
	if offer(speaker, q, {
		say("I can't go anywhere without my bell. It's how the others find me."),
		say("You've still got it, right? Give it back to me, please!"),
	}) and not user:hasItem(catBell) then
		user:gainItem(catBell)
	end
end

function quests.saveCat2End(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("My bell! *jingle jingle* Thanks, kid. You're all right."),
	}) then
		tutorial.advance(user)
	end
end

-- 59005 Wolf Fight, Arby 9390463
function quests.wolfFightStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("Uh-oh. Hear that? The wolves smelled us."),
		say("Fight or flight, hero? ...Fight? Good answer! Take down #b5 wolves#k, then talk to me."),
	}) then
		tutorial.spawnWolves(user)
	end
end

function quests.wolfFightEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("Five wolves, zero scratches. Not bad for a kid!"),
	}) and user.level < wolfFightLevel then
		user:gainExp(user:expToLevel(wolfFightLevel), true)
	end
end

local function apSpent(user: User): boolean
	return user.ap < (user.level - 1) * kLevelUpAp
end

-- 59006 Becoming a Hero..., Arby 9390463. Spending AP later writes ap in beast_tamer_extras.cc
function quests.becomingHeroStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		me("Whoa, I reached level 2! What does that even mean?"),
		say("It means you got #bAbility Points#k. Put them into your stats and you get stronger."),
		say("Press #bS#k and use #bAuto-Assign#k. Then come tell me."),
	}) and apSpent(user) then
		user:quest(tutorial.quest.becomingHero):setEx("ap", tutorial.key.done)
	end
end

talk[ids.becomingHero] = {
	finish = {
		say("Look at those stats. HYAH! Hero-ville, here you come!"),
	},
}

-- 59007 Critter Champs, Arby 9390463
talk[ids.critterChamps] = {
	start = {
		say("Okay, secret time. I'm a member of the #bCritter Champs#k."),
		say("There's four of us: me, Lai, Fort and Eka. And we could use a hero. Want in?"),
	},
}

-- 59008 A Hero's Return to Town, Arby 9390463
function quests.heroReturnStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("I'll round up the rest of the crew. Head back to town and we'll meet you there."),
		say("Just walk back the way you came. Go on, Bran is waiting to be impressed!"),
	}) then
		tutorial.advance(user)
	end
end

-- 59009 Snow Leopard Guardian, Lai
function quests.snowLeopardStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("So you are the one Arby chose. I am Lai. Let us make a pact."),
		say("Press #bShift#k to change modes, then the #bright arrow key#k for my power. In my mode, #bCtrl#k strikes with my claws. Clear out #b5 Kobolds#k."),
	}) then
		tutorial.teachModes(user)
		tutorial.spawnKobolds(user)
	end
end

function quests.snowLeopardEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("Well fought. My power is yours whenever you call on it."),
	}) then
		tutorial.teachModes(user)
	end
end

-- 59011 Restoring HP, Lai
talk[ids.restoringHp] = {
	start = {
		say("You are hurt. I cannot heal like Arby, but these will help."),
		say("Press #bI#k for your inventory and double-click a #bred potion#k."),
	},
}

-- 59013's Rotting Kobolds come in the invasion scene, so it follows at once
function quests.restoringHpEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("Better? Keep the rest. You will need them."),
	}) then
		tutorial.advance(user)
	end
end

-- 59013 Snow Leopard Powah, Lai
function quests.powahStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("More of them. Rotting Kobolds this time. Can you smell them?"),
		say("Use my power again and defeat #b5 Rotting Kobolds#k."),
	}) then
		tutorial.spawnRottingKobolds(user)
	end
end

function quests.powahEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("You learn quickly. Still, they keep coming. Something is driving them here."),
	}) then
		tutorial.advance(user)
	end
end

-- 59015 Like, Grrr and Stuff, Fort
function quests.grrrStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("Lai's quick, sure. But sometimes you just need to hit things REALLY hard."),
		say("Shift, then the #bleft arrow key#k. That's Bear Mode, and #bCtrl#k swings my paw. Now go smash some kobolds!"),
	}) then
		tutorial.teachModes(user)
		tutorial.advance(user)
		user:warp(field.fleeScene)
	end
end

function quests.grrrEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("HA! Did you see 'em fly? With me and Lai backing you up, you'll be one stupendous hero."),
	}) then
		tutorial.teachModes(user)
	end
end

-- 59016 Live to Fight Another Day, Lai
function quests.liveToFightEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker, q, {
		say("You made it up. Good. There are too many of them for us tonight."),
		say("We will wait them out up here."),
	}) then
		tutorial.advance(user)
		user:warp(field.treeScene)
	end
end

-- 59017 From Grandmother's House We Go, Granny Rosanna
talk[ids.grandmother] = {
	finish = {
		say("So you're really leaving to become a hero, are you?"),
		me("I'll be back, Granny. With a cape, probably."),
		say("Eat properly, wash behind your ears, and come home safe. That's all I ask."),
	},
}

-- 59018 The Heroes Set Out!, Arby 9390300
function quests.setOutStart(speaker: Npc, user: User, q: Quest)
	if offer(speaker, q, {
		say("Everybody's waiting just outside town. Ready for your first real adventure?"),
	}) then
		tutorial.advance(user)
		user:warp(field.farewellWalk)
	end
end

-- 59019 Reading Maps, from the quest window: Arby talks
function quests.readingMapsStart(speaker: Npc, user: User, q: Quest)
	offer(speaker:speaker(tutorial.npc.arby), q, {
		say("Press #bW#k to open the World Map, and find Stump Town on it."),
	})
end

function quests.readingMapsEnd(speaker: Npc, user: User, q: Quest)
	if finish(speaker:speaker(tutorial.npc.arby), q, {
		me("Found it! Stump Town, here we come. Maple World is SO big..."),
	}) then
		tutorial.advance(user)
		user:warp(field.departure)
	end
end

-- 59002 proof for the bulb, 59003 trap and 59005 / 59006 keys
function quests.trappedArby(speaker: Npc, user: User)
	if user:questState(tutorial.quest.saveCat1) ~= beastTamer.kStarted then
		speaker:sayOk("Meow? Could you be a hero and get me out of here?")
		return
	end
	if user:questEx(tutorial.quest.saveCat1, "react1") == tutorial.key.done then
		speaker:sayOk("I'm free! You're pretty good with that thing, kid.")
		return
	end
	tutorial.enterCopy(user)
	if user.field:mobCount(tutorial.mob.catTrap) > 0 then
		speaker:sayOk("Don't just stand there! Press #bCtrl#k to tear down that trap!")
		return
	end
	user:quest(tutorial.quest.saveCat1):setEx("react1", tutorial.key.done)
	speaker:sayOk("The trap's in pieces! I'm free! Mrrrow, that feels better.")
end

-- scripts/mob/9390935: the broken trap lights Arby's 59003 bulb
function quests.catTrapBroken(user: User)
	local saveCat1 = tutorial.quest.saveCat1
	if user.fieldId ~= field.trapWoods or user:questState(saveCat1) ~= beastTamer.kStarted then
		return
	end
	if user:questEx(saveCat1, "react1") == tutorial.key.done then
		return
	end
	user:quest(saveCat1):setEx("react1", tutorial.key.done)
	user:message("You smashed the trap to pieces. Hero style.")
end

-- scripts/mob/9390931: the fifth Wolf lights Arby's 59005 bulb
function quests.wolfKilled(user: User)
	local wolfFight = tutorial.quest.wolfFight
	if user:questState(wolfFight) ~= beastTamer.kStarted then
		return
	end
	if user:questEx(wolfFight, "mob") == tutorial.key.returnCount then
		return
	end
	if tutorial.kills(user, wolfFight, 0) < tutorial.wolfCount then
		return
	end
	user:quest(wolfFight):setEx("mob", tutorial.key.returnCount)
	user:message("You beat all five wolves! Talk to Arby.")
end

-- al_tuto01 (Arby 9390463): writes the keys 59005 and 59006 end on
function quests.woodsArby(speaker: Npc, user: User)
	if user:questState(tutorial.quest.wolfFight) == beastTamer.kStarted then
		if user:questEx(tutorial.quest.wolfFight, "mob") == tutorial.key.returnCount then
			speaker:sayOk("Those wolves won't bother anyone now. Talk to me when you're ready.")
		elseif tutorial.kills(user, tutorial.quest.wolfFight, 0) >= tutorial.wolfCount then
			user:quest(tutorial.quest.wolfFight):setEx("mob", tutorial.key.returnCount)
			speaker:sayOk("You beat all five wolves! Okay, okay, you're pretty heroic.")
		else
			tutorial.spawnWolves(user)
			speaker:sayOk(`There are still wolves around! Get them all! (#b{tutorial.kills(user, tutorial.quest.wolfFight, 0)}#k / {tutorial.wolfCount})`)
		end
		return
	end
	if user:questState(tutorial.quest.becomingHero) == beastTamer.kStarted then
		if user:questEx(tutorial.quest.becomingHero, "ap") == tutorial.key.done then
			speaker:sayOk("Feeling stronger? Told you. Cats always know.")
		elseif apSpent(user) then
			user:quest(tutorial.quest.becomingHero):setEx("ap", tutorial.key.done)
			speaker:sayOk("There you go! Your Ability Points are in. You look a lot more heroic already.")
		else
			speaker:sayOk("Press #bS#k to open your stats, then hit #bAuto-Assign#k. Trust the cat.")
		end
		return
	end
	speaker:sayOk("A cat's got places to be, kid. Check your quests if you need a hint.")
end

-- The critters' clicks: a hint, and the way on from 866137000
-- A click on a line NPC after the step is done moves the user on, the recovery for a refusing portal
local function moveOn(speaker: Npc, user: User, idle: string)
	if tutorial.stepExit(user, user.fieldId) ~= nil then
		speaker:sayOk("You're all done here. Off you go!")
		tutorial.advance(user)
		return
	end
	speaker:sayOk(idle)
end

function quests.critter(speaker: Npc, user: User)
	if user.fieldId == field.outskirtsCritters and user:questState(tutorial.quest.readingMaps) == beastTamer.kCompleted then
		if speaker:askYesNo("Ready to head for Stump Town?") then
			user:warp(field.departure)
		end
		return
	end
	-- 59019 has no start NPC, so the crew offers it beside the quest window
	if user.fieldId == field.outskirtsCritters and user:questState(tutorial.quest.setOut) == beastTamer.kCompleted then
		local readingMaps = user:quest(tutorial.quest.readingMaps)
		if readingMaps.state == beastTamer.kNotStarted then
			quests.readingMapsStart(speaker, user, readingMaps)
			return
		end
	end
	moveOn(speaker, user, "We're right behind you, hero. Keep an eye on your quest window.")
end

-- Granny Rosanna, Hilga and Bran
function quests.villager(speaker: Npc, user: User)
	moveOn(speaker, user, "Run along now, and keep an eye on your quest window.")
end

return quests
