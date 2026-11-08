--!strict
-- The Demon after the tutorial, both branches: the Resistance arrival (23230-23240), Mastema's advancements and 23220
local demon = require("lib/demon")

local demonJob = {}

export type Pages = { string }

local player = { playerSpeaks = true }

local function sayPages(npc: Npc, pages: Pages)
	for index, page in pages do
		if index == 1 then
			npc:sayNext(page)
		else
			npc:sayNextPrev(page)
		end
	end
end

-- The quest window's offer as a talk: the pages, the question, then the start or the decline
local function offer(npc: Npc, quest: Quest, pages: Pages, question: string, accepted: string?, declined: string): boolean
	sayPages(npc, pages)
	if not npc:askAccept(question) then
		npc:sayOk(declined)
		return false
	end
	if not quest:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return false
	end
	if accepted ~= nil then
		npc:sayOk(accepted)
	end
	return true
end

-- The quest window's end as a talk: the pages, then the act
local function finish(npc: Npc, quest: Quest, pages: Pages, closing: string?): boolean
	sayPages(npc, pages)
	if not quest:complete(npc.id) then
		npc:sayOk("Make some room in your inventory first.")
		return false
	end
	if closing ~= nil then
		npc:sayOk(closing)
	end
	return true
end

export type Step = {
	quest: number,
	start: ((npc: Npc, user: User, quest: Quest) -> ())?,
	finish: ((npc: Npc, user: User, quest: Quest) -> ())?,
	-- What the NPC says while the quest is started and its end demand is not met
	waiting: string?,
}

-- Runs the first step this NPC can start or end. False when none applies
local function runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for _, step in steps do
		local quest = user:quest(step.quest)
		local start = step.start
		if quest.state == demon.kNotStarted and start ~= nil and quest:canStart(npc.id) then
			start(npc, user, quest)
			return true
		end
		if quest.state == demon.kStarted then
			local finishStep = step.finish
			if finishStep ~= nil and quest:canComplete(npc.id) then
				finishStep(npc, user, quest)
				return true
			end
			if step.waiting ~= nil then
				npc:sayOk(step.waiting :: string)
				return true
			end
		end
	end
	return false
end

-- The training rooms of the elevator (portal enterResiTR, Elevator Control intoResiTR), with the quests that open each
export type TrainingRoom = {
	field: number,
	name: string,
	quests: { number },
}

demonJob.trainingRooms = {
	{ field = demon.field.trainingRoomA, name = "Underground 2nd Floor Training Room A", quests = { 23103, 23231, 23235 } },
	{ field = demon.field.trainingRoomB, name = "Underground 3rd Floor Training Room B", quests = { 23104, 23232, 23236 } },
	{ field = demon.field.trainingRoomC, name = "Underground 4th Floor Training Room C", quests = { 23105, 23233 } },
	{ field = demon.field.trainingRoomD, name = "Underground 5th Floor Training Room D", quests = { 23106, 23234 } },
} :: { TrainingRoom }

-- The Map.wz out00 portal of every training room, where the elevator opens
local trainingRoomPortal = "out00"

function demonJob.elevator(speaker: Npc, user: User)
	local names: { string } = {}
	for _, room in demonJob.trainingRooms do
		table.insert(names, room.name)
	end
	local choice = speaker:askMenu("An elevator that will take you to your desired training room. Choose the floor you'd like to go to.", names)
	local room = demonJob.trainingRooms[choice + 1]
	if room == nil then
		return
	end
	for _, questId in room.quests do
		if user:questState(questId) ~= demon.kNotStarted then
			user:warp(room.field, trainingRoomPortal)
		end
	end
	speaker:sayOk("You are not at the right level to go there yet.")
end

-- The Resistance and You (23230), Quest.wz Say 23230 end
local function finishResistanceAndYou(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"How's life here? The basement's a little stuffy, I know. We'll get you a fan or something. Oh, did you have a question?",
		"The Resistance? Well, I can't give you the details, but I can tell you this. When the Black Wings took over #m310000000#, there were those who rejected oppression and took a stand. They formed the Resistance, and struck back at the Black Wings. Now, the Black Wings are planning the resurrection of the Black Mage, and their base is at the Verne Mine, where you were found.",
		"Oh, they're a nasty bunch. To resurrect the Black Mage, the Black Wings do all sorts of evil deeds in #m310000000# and at Verne Mine. They even perform experiments on living things... *shudder*",
		"Sorry, but it's hard for me to hide my disgust. If you stick around, we'll show you more of the Resistance and the Black Wings.",
		"You look grim, but don't worry. It'll take more than the Black Wings to stop us!",
	}, "For now, we must operate in secret. These are dangerous times.")
end

local function offerWarriorInstructor(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {}, "Don't you feel free now, #h0#? You were in the ground for so long. Anyway, I have something for you to do. Are you free now?", "There's a Warrior instructor named #p2151000# in the Resistance. He doesn't have much to do, though, so he's more of a Basic Training instructor now. Since your body has weakened, maybe you should check out his training courses. Might do you some good! #b#p2151000##k is in #b#m310010010##k.", "Well, all right. Just come back when you have time.")
end

local function offerBlackWingSpy(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Oh, good. You're here. This probably has something to do with you...",
		"A Black Wing Spy has gotten into Resistance Headquarters. One of our guards spotted him, but he vanished in a black flash. If the spy is allowed to escape, the whole Resistance will be in danger.",
		"He might even report about you, so I suggest laying low until we find the spy and dispose of him.",
	}, "Since this is an emergency, I'll end things here.", "Limit your movement around the base. In particular, stay away from #m310010010#, since it is not regularly patrolled.", "Further information is restricted on a need-to-know basis. Since you are not a full Resistance member, all you need to know is to stay out of the way.")
end

local function finishBlackWingSpy(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"You found the spy?! Incredible! How did you do that?",
		"The Hangar at the Training Room Entrance, eh? We searched there, too... Say, can you sense the dark energy their agents use? Is that it?",
	}, "Whatever your reasons are, you've been a huge help to the Resistance. Thank you so much.")
end

local function offerJoiningTheResistance(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Any suspicions we had about your loyalties are gone. You've saved Resistance Headquarters, and for that, you have earned our trust.",
		"Ah, my apologies, #h0#. Now, have you considered joining forces with us, to battle the Black Mage?",
		"According to #p2151000#, your training went quite well. But, with all due respect, #h0#, you are only one...person? Demon? Whatever. The Black Mage has powerful followers in the Black Wings, and together, I think we can take them down.",
		"If you truly want to fight the Black Mage alone, I won't stop you. But together, we can be far more powerful.",
	}, "What do you say?", "Excellent! Then, welcome to the Resistance! The Black Wings don't stand a chance. Oh, #b#p2151000##k told me that he prepared something for you. You should see what it is. #b#p2151000##k is in #b#m310010010##k.", "That is quite unfortunate. By joining forces, we could do a lot more damage to our enemies...")
end

-- The First Mission (23240) at Claudine: q23240e and her talk
function demonJob.finishFirstMission(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Good to see you, #h0#. I manage missions for the whole Resistance.\r\nI think we're going to get to know each other very well.",
	}, "When I have a mission for you, I'll let you know. Until then, keep training. The Black Wings will not wait for us.")
end

-- 23230 has no start NPC: a Demon who talks to Claudine first starts and ends it at once
local function talkResistanceAndYou(npc: Npc, user: User, quest: Quest)
	if quest:start() then
		finishResistanceAndYou(npc, user, user:quest(quest.id))
	end
end

local claudineSteps: { Step } = {
	{ quest = 23230, start = talkResistanceAndYou, finish = finishResistanceAndYou },
	{ quest = 23278, start = offerWarriorInstructor, waiting = "#b#p2151000##k is in #b#m310010010##k." },
	{
		quest = 23238,
		start = offerBlackWingSpy,
		finish = finishBlackWingSpy,
		waiting = "#m310010010# is mostly unsecured, so stay away from there. The spy might be around there, so we're sending a team up as soon as they finish sweeping the other areas.",
	},
	{ quest = 23239, start = offerJoiningTheResistance, waiting = "#b#p2151000##k is in #b#m310010010##k." },
	{ quest = 23240, finish = demonJob.finishFirstMission },
}

-- Claudine (2151003) for a Demon Slayer or Avenger. False when nothing of the Demon line applies
function demonJob.claudine(npc: Npc, user: User): boolean
	if not demon.isDemon(user) then
		return false
	end
	return runSteps(npc, user, claudineSteps)
end

local function finishWarriorInstructor(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "Hey there, slayer! How are you doing?" }, "You are here for training? My, how the mighty have fallen. Well, I've got some time...I guess I can train you. Just be ready for anything! My training is intense...commander!")
end

local function trainingOffer(pages: Pages, question: string, accepted: string, declined: string)
	return function(npc: Npc, user: User, quest: Quest)
		offer(npc, quest, pages, question, accepted, declined)
	end
end

local function trainingFinish(pages: Pages, closing: string)
	return function(npc: Npc, user: User, quest: Quest)
		finish(npc, quest, pages, closing)
	end
end

local function finishJoining(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Hey! I heard you've joined the Resistance. Good choice! Since we have no Warriors in the Resistance, I have some leftover items you can have. Interested?",
		"Oh, don't be such a snob. Try 'em out!",
	}, "Check your inventory.")
end

local function offerFirstMission(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Now that you've got equipment, I'm sure the brass is going to start giving you missions. When you go talk to #b#p2151003##k in #b#m310010000##k, she'll give you your first mission.",
	}, "She's a Thief instructor, but gives missions now since she has no students. Be nice to her, and she'll give you the fun ones!", "Now that you're in the Resistance, you'll look like a normal person outside of headquarters. Never speak of the Resistance outside of the base. Only discuss your missions when you return here. Understood?", "Nervous about your first mission? Don't worry. #p2151003# will give you a good one.")
end

local function offerStrangeBeast(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Hey, #h0#. You've been tearing it up, huh? The whole Resistance is talking about your skills.",
	}, "See, you're the kind of person we need to take care of the #r#o9001036##k. This thing's been appearing outside the city randomly, scaring people and vanishing.", "All right. The last sighting was near the fountain at #m310020100#, so I suggest starting there.", "Well, I sure thought you would be interested in a challenge. Suppose I was wrong...but if you change your mind, come on back.")
end

local elexSteps: { Step } = {
	{ quest = 23278, finish = finishWarriorInstructor },
	{
		quest = 23231,
		start = trainingOffer({ "Ready for some training? A little self-defense never hurt anyone! Except the bad guys, of course." }, "You look pretty experienced, so this should be no sweat for you. Our training program has three parts, and the first focuses on agility. Ready to test your reflexes?", "Agility Training is pretty simple. Enter #b#m310010100##k and eliminate #r30 #o9300409#s#k. Boom, done. Now, the challenge is that #o9300409#s can turn invisible. That means you have to time your attacks to hit them when they appear.", "Hey, doesn't bother me. I don't need weak people slowing down my courses."),
		finish = trainingFinish({ "Well, you sure blew through those #o9300409#s. Impressive! You measure up to our trainees, at least. Of course, that was just part 1." }, "The next course is ready, so let me know when you want to start."),
		waiting = "You really can't eliminate #r30 #o9300409#s#k? I guess that long sleep really took it out of you. Take the elevator to #b#m310010100##k.",
	},
	{
		quest = 23232,
		start = trainingOffer({}, "Next, we're going to work on your attack power. Sure, you'll learn new skills and crazy techniques, but your basic attacks are your bread and butter. You...DO eat bread and butter, right?", "Go to #b#m310010200##k and eliminate #r40#k #r#o9300410#s#k. They self-destruct exactly 10 seconds after you attack them, so you have to beat them fast.", "Yeah, I know it's tough right now, but I can see the your potential...you're gonna make a great Warrior someday. Don't give up!"),
		finish = trainingFinish({ "Whoa, you took out those #o9300410#s? Remarkable...most trainees get stuck on this stage. I wonder if you can handle the next one, too." }, "Tell me when you're ready to move on."),
		waiting = "You still haven't eliminated #r40 #o9300410#s#k? Look, get in there, and hit 'em hard! I see that spark in your eye...I know you can do it!",
	},
	{
		quest = 23233,
		start = trainingOffer({ "Ready for the third course? Truly great Warriors need the endurance to stand through constant attacks. Otherwise, you'll tire too quickly, and start getting sloppy. You don't wanna be sloppy, do you?" }, "Now, you ready for the next level?", "When you enter #b#m310010300##k, you'll find some #r#o9300411#s#k. They're strong and have high HP, so you have to wear them down. Stick with it, and eliminate #r10 #o9300411#s#k.", "Are you giving up now? You are a strange one...come this far, only to quit..."),
		finish = trainingFinish({
			"You actually finished off those #o9300411#s. Amazing. You're fast, you're strong, and you're hardy. I say you're well on your way to becoming a great Warrior. Or, dare I say it...a Legendary Warrior? Ha!",
			"Hey, don't look so glum, chum. You're not nervous about the final training course, are you?",
		}, "All right, time to put it all together. Finish this last course, and you'll be done with your Resistance training. Let me know when you're ready."),
		waiting = "Haven't taken out #r10 #o9300411#s#k yet, huh? Maybe I should have had you run some laps around the base first.",
	},
	{
		quest = 23234,
		start = trainingOffer({ "Hey, this is just procedure. All trainees have to finish this final course. Don't give up now!" }, "Inside #b#m310010400##k, you'll find plenty of #r#o9300412#s#k. You need to eliminate #r15#k of them, and they can fly! Can you do it?", "For close-combat Warriors, there is nothing trickier than hunting something that can fly. You need to be quick, strong, and patient to bring them down.", "Ha! You're scared of flying monsters, huh? Can't say I blame you, but you gotta get over it to be a true Warrior."),
		finish = trainingFinish({ "Well, you sure showed those #o9300412#s. I think you've got more talent than you're letting on... You've passed my training courses, but I hope you'll come back and share some stories with me sometime..." }, "Unfortunately, this is all the training I'm authorized to give you. If you want more, you're welcome to run through the courses again yourself."),
		waiting = "Don't sweat it...flying enemies are the worst. Keep at it, and you'll bring down #r15 #o9300412#s#k eventually.",
	},
	{ quest = 23239, finish = finishJoining },
	{ quest = 23240, start = offerFirstMission, waiting = "#b#p2151003##k is in #b#m310010000##k. Go see her." },
	{ quest = 23210, start = offerStrangeBeast, waiting = "Start by checking the fountain at #m310020100#. You found the Black Wing Spy, so I imagine this should be no problem for you." },
}

-- Elex (2151000) for a Demon Slayer or Avenger. False when nothing of the Demon line applies
function demonJob.elex(npc: Npc, user: User): boolean
	if not demon.isDemon(user) then
		return false
	end
	return runSteps(npc, user, elexSteps)
end

-- Mastema's lines when she stops pretending to be a monster (Quest.wz Say 23210 end)
local function finishStrangeBeast(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"Wait, you can...! C-commander? It...it really is you, Commander #h0#! Oh, no, wait, wait! It's me, #p2151009#!",
		"An impostor? Me? How could you even... Oh, right, I'm a cat. I keep forgetting that. Here, lower your weapon, and I'll explain everything.",
		"Let me just say...it's such a relief to see you again, #h0#... I knew the Black Mage couldn't beat you. As for me...it happened the day I left #m270000100# to deliver the letter to the heroes. You see, I actually found them!",
		"The heroes were on their way to fight the Black Mage. I was about to give them the letter, when #p2159308# appeared and attacked me! He wounded me terribly...so badly, that all I could do was change into this form to survive.",
	}, "Since then, I've been wandering the world, seaching for you, #h0#. I have almost no powers in this form...it's been difficult.")
end

local function offerMonstersIdentity(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"Do you remember the Valley of the Dragons, #h0#? That was the first time I met you, when you saved me from the dragons...",
		"Oh...I'm so glad my search is finally over. How have you been, #h0#?",
	}, "Wow. You did well to survive this long, then. I suppose you'll want to know what happened after you were...egged, yes?", "Okay. Get comfortable...this might take awhile.", "Relax, it's me! A little fuzzier, maybe, but you can still ask me anything!")
end

local function finishMonstersIdentity(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, {
		"After receiving the letter, the heroes defeated the commanders, and faced the Black Mage directly. During the battle, they realized defeating him completely would be nearly impossible, so they sealed him away instead.",
		"The commanders at the #m270000100# were defeated by the heroes, but that doesn't necessarily mean they're gone. As for the commanders who weren't at the #m270000100#, their whereabouts remain unknown. They're probably hidden away, plotting the Black Mage's return.",
		"The heroes? After they sealed the Black Mage, they all kinda disappeared. Some people said they've returned, but people say lots of things.",
		"Anyway, #h0#, what's the plan now? I mean, you can always count on #p2153006# to serve you. In this form, I doubt I'm strong enough to fight alongside you, #h0#, but I can help in other ways.",
		"W-what? No! I can't stay here...they'll surely chase me with brooms! Or spray me with water bottles!",
		"Did...did you just call me...? Um, right, never mind. A pet, huh? Better than nothing, I guess.",
	}, "Right. Should we be off? I'll meet you at #b#m310010000##k.")
end

local function finishDidItWork(npc: Npc, user: User, quest: Quest)
	finish(npc, quest, { "So, you remember this place! Good to see your memory's improving." }, "We need privacy for this training, so I chose this place. Let me know when you're ready to start.")
end

-- Sparring with Mastema (23214, twin 23218): q23214s / q23218s and her talk
function demonJob.startSpar(npc: Npc, user: User, quest: Quest)
	demon.ensureTwinRecord(user)
	if quest.state == demon.kNotStarted then
		npc:sayNext("There! That's my original form from the past. Oh, I looked so good.")
		npc:sayNextPrev("Now, this copy won't be as powerful as I really was. It's just a reflection, after all. Still, it should give you a decent challenge. Oh, and if you want to repeat this, you have to forfeit the quest and start over. It's a pain, but that is the rule.")
		if not npc:askAccept("Ready?") then
			npc:sayOk("Take your time. My copy isn't going anywhere.")
			return
		end
		if not quest:start(npc.id) then
			npc:sayOk("You're not ready for this yet.")
			return
		end
	end
	user:createInstance(demon.event.mastemaSpar, demon.field.alternatePark)
end

-- q23214e / q23218e: job 3111 with Awakened Demon or 3121 with Abyssal Avenger, and the branch's Force Shield of Authority
function demonJob.finishSpar(npc: Npc, user: User, quest: Quest)
	npc:sayNext("How did it go? Did my copy give you any trouble? Hey... it didn't... say anything weird, did it? Well anyway, let me record your status in my little book here...")
	if not demon.advance(npc, user, quest, { demon.job.slayer2, demon.job.avenger2 }) then
		return
	end
	npc:sayNext("I'm glad I could help you. Now, if you'll excuse me, I used up too much of my power, so I'm going to pass out...")
	npc:sayOk("I used too much power, that's why I turned red!")
end

local mastemaSteps: { Step } = {
	{ quest = demon.quest.strangeBeast, finish = finishStrangeBeast, waiting = "Meow! Meow, meow! Meow? Meow meow." },
	{ quest = demon.quest.monstersIdentity, start = offerMonstersIdentity, finish = finishMonstersIdentity },
	{ quest = demon.quest.didItWork, finish = finishDidItWork },
}

-- Mastema (2153006) at the fountain (931050110)
function demonJob.mastema(npc: Npc, user: User)
	if not demon.isDemon(user) then
		npc:sayOk("I'm tired of being a cat. So many hairballs...")
		return
	end
	if runSteps(npc, user, mastemaSteps) then
		return
	end
	demon.ensureTwinRecord(user)
	local spar = user:quest(demon.sparringQuest(user))
	if spar.state == demon.kStarted then
		if spar:canComplete(npc.id) then
			demonJob.finishSpar(npc, user, spar)
			return
		end
		if npc:askYesNo("My copy is still waiting for you. Shall I send you back to the Alternate Edelstein Park?") then
			demonJob.startSpar(npc, user, spar)
		end
		npc:sayOk("Come back when you're ready.")
		return
	end
	if spar.state == demon.kNotStarted and spar:canStart(npc.id) then
		demonJob.startSpar(npc, user, spar)
		return
	end
	npc:sayOk("I'm tired of being a cat. So many hairballs...")
end

local function offerContract(npc: Npc, user: User, quest: Quest)
	offer(npc, quest, {
		"#h0#! I had a great idea. You need more battle power, right, #h0#? Well, I still have mine...it's just trapped in this cat body. I could give it to you, #h0#, if you wanted.",
		"Really? I'm not surprised. Spending hundreds of years as a little furball would change anyone. Now, are we gonna do a contract, or what?",
	}, "Oh, relax. I'll grant you my demon powers, not my feline powers. You're not going to start chasing mice or anything. You'll get much stronger, and I'll be able to speak to you at any time. It's win-win! C'mon, #h0#. Let's do it!", "Excellent! I'll prepare the ritual. You...take a walk or something. Talk to me in a bit.", "You sure you don't want my power? It's good power. Really good. Think it over.")
end

-- Contract with Mastema (23212): q23212e, job 3110 with Dark Warrior or 3120 with Fury Incarnate, and the branch's Force Shield of Will
function demonJob.finishContract(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Everything is ready. Let us begin the contract ritual. Focus your mind, and reach out to me...\r\n\r\n#b(You feel a strange energy flowing into you.)#k")
	if not demon.advance(npc, user, quest, { demon.job.slayer1, demon.job.avenger1 }) then
		return
	end
	npc:sayOk("There... our contract is made. Now we can communicate through our minds. Isn't that neat?")
end

local function offerDidItWork(npc: Npc, user: User, quest: Quest)
	sayPages(npc, {
		"#h0#. #h0#, can you hear me?",
		"Oh, did I startle you? Hee hee... I mean, sorry. I wanted to make sure you could hear me, #h0#. Otherwise, this whole contract thing would be really boring for me. Hey, did you get some of your power back?",
		"You should take your training more seriously, #h0#. I know you used to be a big-shot commander, but all that power is gone until you find a way to build it back up. Besides, the Black Mage's minions are probably looking for you, #h0#. I've thought of a way to help you, so meet me at the lot at #m310020100#.",
	})
	if not npc:askAccept("I'll teleport you right to #b#m310020100# if you accept#k. Do you remember the Vacant Lot in #m310020100#?") then
		npc:sayOk("Ha! You think you can refuse me, huh? Well, I'm in your head now! I can just keep talking until you do what I say. I'll just talk and talk and talk...")
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("Hmm, not now. Come back to me in a bit.")
		return
	end
	demon.ensureTwinRecord(user)
	user:warp(demon.field.edelsteinPark2)
end

-- True Awakening (23215, twin 23219): q23215s / q23219s, the Crack in Time at the Path of Time
function demonJob.startAwakening(npc: Npc, user: User, quest: Quest)
	demon.ensureTwinRecord(user)
	npc:sayNext("How's your training going, #h0#?")
	npc:sayNextPrev(`#p{demon.npc.mastemaCat}#. I was preparing to speak with you.`, player)
	npc:sayNextPrev("Really? Cool! I mean, um, yes, #h0#. What is it?")
	npc:sayNextPrev("I wish to repeat my previous training.", player)
	npc:sayNextPrev("Previous training? Guess you've hit another wall, then. I don't think repeating that training is going to help, #h0#...")
	npc:sayNextPrev("I understand, but I seem to be out of options.", player)
	npc:sayNextPrev("Hm. Wait...wait! I've got an idea. Ohh, I've got a really good idea! You want to get back to your old power level, right, #h0#? In that case, you should practice against #h0#! Or, more specifically, #h0# from the past.")
	npc:sayNextPrev("Normally the Temple of Time is the only place where you can tinker with time, but I found another, #h0#. Word is, there is something wrong with time in Ludibrium. There's a place called #bPath of Time#k on Ludibrium's Clock Tower Bottom Floor. I can stabilize the Crack in Time so you can travel to where you need to go.")
	if not npc:askAccept("Entering the Crack in Time will shift you to a point in the past, but don't worry about messing things up. The way this works, your actions won't affect the future. Shall we go?") then
		npc:sayOk("I know it sounds crazy, but I'm sure it's just crazy enough to work!")
		return
	end
	if not quest:start(npc.id) then
		npc:sayOk("Hmm, not now. Come back to me in a bit.")
		return
	end
	user:warp(demon.field.pathOfTime, "pt00")
end

-- q23215e / q23219e: job 3112, Dark Hero and the Force Shield of Extremes
function demonJob.finishAwakening(npc: Npc, user: User, quest: Quest)
	if not demon.isSlayer(user) then
		npc:sayOk("Your path is not the Slayer's.")
		return
	end
	npc:sayNext("You made it back, #h0#! How are you feeling?")
	npc:sayNextPrev("Fighting myself from the past wasn't easy, but I remembered many of the skills I had forgotten.", player)
	if not npc:askYesNo("Excellent! I was hoping it would work like that. You really do feel strong now. Hey, #h0#, do you want me to write this all down for you?") then
		npc:sayOk("Tell me when you're ready.")
		return
	end
	if not demon.advance(npc, user, quest, { demon.job.slayer3 }) then
		return
	end
	npc:sayOk("Sounds like you've gotten all your old powers back. For now, #h0#, I suggest you focus on training steadily and improving your basics.")
end

-- Calm Before the Storm (23221): q23221s, a solo Innerscape (924020020) against the Avenger's Inner Rage
function demonJob.startInnerRage(npc: Npc, user: User, quest: Quest)
	if quest.state == demon.kNotStarted then
		npc:sayNext("#h0#. Have you fulfilled your mission?")
		npc:sayNextPrev(`#p{demon.npc.mastemaCat}#, I wanted to talk to you...`, player)
		npc:sayNextPrev("(Eh?! #h0# wanted to talk to me!?) Ah, yes? About what?")
		npc:sayNextPrev("I would like to repeat my training.", player)
		npc:sayNextPrev("Repeat? Ah, you must have hit another wall. I doubt more of the same is going to help, #h0#...")
		npc:sayNextPrev("I understand, but I seem to be out of options.", player)
		npc:sayNextPrev("Hm. Wait...wait! I've got an idea. Ohh, I've got a really good idea! You want to get back to your old power level, right, #h0#? In that case, you should tap into your vengeance! Why don't you practice against your inner rage?")
		npc:sayNextPrev("Inner rage?", player)
		npc:sayNextPrev("Yes! Rage is a potent source of power. I mean, you know that. But you won't have full access to it until you conquer it fully.")
		npc:sayNextPrev("You have a point. How can I fight my inner rage, though?", player)
		npc:sayNextPrev("Well, #h0#... I just happen to have the power to send you inside...yourself. It's not as weird as it sounds. More like meditation, really.")
		npc:sayNextPrev("But you won't be completely out of danger. #rThe damage you sustain there will transfer to your real body.#k")
		if not npc:askYesNo("Are you ready? #b(Press Yes to move automatically. You will have to forfeit the quest and restart if you fail.)#k") then
			npc:sayOk("Your rage isn't going anywhere. Come back when you're ready to face it.")
			return
		end
		if not quest:forceStart(npc.id) then
			npc:sayOk("Hmm, not now. Come back to me in a bit.")
			return
		end
	end
	user:createInstance(demon.event.innerRage, demon.field.innerscape)
end

-- q23221e: job 3122, Rage Master and the Force Shield of Extremes
function demonJob.finishInnerRage(npc: Npc, user: User, quest: Quest)
	npc:sayNext("You made it back, #h0#! How are you?")
	npc:sayNextPrev("I didn't know I had such anger within me. It is not easy to control.", player)
	if not npc:askYesNo("But you succeeded, #h0#! I should write this down for posterity, right?") then
		npc:sayOk("Tell me when you're ready.")
		return
	end
	if not demon.advance(npc, user, quest, { demon.job.avenger3 }) then
		return
	end
	npc:sayOk("Your inner rage is now under your control, #h0#! All that's left for you is to keep training.")
end

-- 23221 at the cat for a Demon Avenger: the offer, the end, or the way back into a failed fight. False when none applies
local function innerRageTalk(npc: Npc, user: User): boolean
	local storm = user:quest(demon.quest.calmBeforeTheStorm)
	if storm.state == demon.kNotStarted and storm:canStart(npc.id) then
		demonJob.startInnerRage(npc, user, storm)
		return true
	end
	if storm.state ~= demon.kStarted then
		return false
	end
	if storm:canComplete(npc.id) then
		demonJob.finishInnerRage(npc, user, storm)
		return true
	end
	if npc:askYesNo("It's not easy to control one's anger, but you must learn if you want to proceed. Shall I send you back to your inner world? #r(The damage you sustain there will transfer to your real body.)#k") then
		demonJob.startInnerRage(npc, user, storm)
	end
	npc:sayOk("Come back when you're ready to face your inner rage.")
	return true
end

-- Mastema the cat (2151009) in the Secret Plaza
function demonJob.mastemaCat(npc: Npc, user: User)
	if not demon.isDemon(user) then
		npc:sayOk("Meow! Need something?")
		return
	end
	local contract = user:quest(demon.quest.contractWithMastema)
	if contract.state == demon.kNotStarted and contract:canStart(npc.id) then
		offerContract(npc, user, contract)
		return
	end
	if contract.state == demon.kStarted then
		demonJob.finishContract(npc, user, contract)
		return
	end
	local didItWork = user:quest(demon.quest.didItWork)
	if didItWork.state == demon.kNotStarted and didItWork:canStart(npc.id) then
		offerDidItWork(npc, user, didItWork)
		return
	end
	if didItWork.state == demon.kStarted then
		npc:sayOk("Did you really forget? Wow, maybe we should work on your brains, first. Joking, joking! Don't look at me like that. Just come to the empty lot at #b#m310020100##k.")
		return
	end
	if demon.isAvenger(user) then
		if not innerRageTalk(npc, user) then
			npc:sayOk("Meow! Need something?")
		end
		return
	end
	demon.ensureTwinRecord(user)
	local awakening = user:quest(demon.awakeningQuest(user))
	if awakening.state == demon.kNotStarted and awakening:canStart(npc.id) then
		demonJob.startAwakening(npc, user, awakening)
		return
	end
	if awakening.state == demon.kStarted then
		if awakening:canComplete(npc.id) then
			demonJob.finishAwakening(npc, user, awakening)
			return
		end
		npc:sayOk("Meet me at the bottom floor of the #m220000000# clocktower, and I'll open a Crack in Time for you.")
		return
	end
	npc:sayOk("Meow! Need something?")
end

-- Mastema at the Path of Time (2159331, Npc.wz enter_TimeGap): the Crack in Time
function demonJob.enterTimeGap(npc: Npc, user: User)
	local awakening = user:quest(demon.awakeningQuest(user))
	if not demon.isSlayer(user) or awakening.state ~= demon.kStarted then
		npc:sayOk("How can you fight your past?")
		return
	end
	if awakening:canComplete() then
		npc:sayOk("You've faced your past self already. Go back to the Secret Plaza, and I'll meet you there.")
		return
	end
	if not npc:askYesNo("Are you ready, #h0#? If you are, I'll send you to the past through the Crack in Time. You were powerful in the past, #h0#, so be careful.") then
		npc:sayOk("Take your time. The Crack in Time is not going anywhere.")
		return
	end
	user:createInstance(demon.event.pastSelf, demon.field.templeOfThePast1)
end

-- Love Lost, but not Forgotten (23220): q23220e, Hero's Echo and Vengeance Incarnate, or Ultimate Avenger for a 3122
function demonJob.finishLoveLost(npc: Npc, user: User, quest: Quest)
	local medalId = if demon.isAvenger(user) then demon.medal.ultimateAvenger else demon.medal.vengeanceIncarnate
	local medal = { [medalId] = 1 }
	if not user:canExchange(medal) then
		npc:sayOk("I should make some room in my Equip inventory.", player)
		return
	end
	npc:sayNext("This feeling...", player)
	npc:sayNextPrev("I've never felt this before when I was a commander.", player)
	npc:sayNextPrev("I feel like I've also gained a new power.", player)
	npc:sayNextPrev("I will never forget my past and mission.", player)
	npc:sayOk("I will vanquish the Black Mage and atone for my sins so that no one needs to walk down my path.", player)
	if not quest:complete() then
		return
	end
	user:teachSkill(demon.skill.herosEcho, demon.skillLevel)
	user:exchange(medal)
end

-- The medal title quests 29958-29962: the medal came with the advancement before
function demonJob.recordMedal(quest: Quest)
	if quest.state == demon.kNotStarted then
		quest:start()
	end
	if quest.state == demon.kStarted then
		quest:complete()
	end
end

-- The Demon Avenger's title quests 32000-32004: the demand holds the medal, the chat line names it
function demonJob.recordAvengerTitle(user: User, quest: Quest)
	local title = demon.avengerTitles[quest.id]
	if title == nil then
		return
	end
	if quest.state == demon.kNotStarted and not quest:start() then
		return
	end
	if quest.state == demon.kStarted and quest:complete() then
		user:message(`You obtained the <{title.name}> medal.`)
	end
end

return demonJob
