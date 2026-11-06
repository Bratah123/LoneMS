--!strict
-- Maha's advancements: 21200-21202, 21300-21303, 21400-21401 and 21500, with Sir Blacksmith and Tititi
local advancement = require("lib/job_advancement")
local aran = require("lib/aran")

local aranJob = {}

-- scripts/event names of the advancement tests
aranJob.event = {
	mirrorCave = "aran_mirror_cave",
	crow = "aran_crow",
	cliff = "aran_cliff",
	maha = "aran_maha",
}

-- The 21202 end demand
aranJob.signCount = 30
-- The Quest.wz 21500 act medal, Aran the Hero
aranJob.heroMedal = 1142133

local player = { playerSpeaks = true }

export type CallBack = {
	offer: { string },
	accept: string,
	yes: string,
	no: string,
}

-- Lilin's calls back to Rien at 30, 60 and 100, Quest.wz Say 21200, 21300 and 21400
aranJob.callBacks = {
	[21200] = {
		offer = {},
		accept = "How is training going? Wow, you've reached such a high level! That's amazing. I knew you would do just fine on Victoria Island... Oh, look at me. I'm wasting your time. I know you're busy, but you'll have to return to the island for a bit.",
		yes = "Your #b#p1201001##k in #b#m140000000##k is acting strange all of a sudden. According to the records, the Polearm acts this way when it is calling for its master. #bPerhaps it's calling for you.#k Please return to the island and check things out.",
		no = "Come and see me when you have a moment. The #p1201001# will not stop acting up until you do.",
	},
	[21300] = {
		offer = {
			"I see that you've reached Lv. 60. You've still got a long way to go, but compared to when we first met, you've made a lot of progress!",
		},
		accept = "But first, you must head to #b#m140000000##k. Your #b#p1201001##k is acting weird again. I think it has something to tell you. It might be able to restore your abilities, so please hurry.",
		yes = "Anyway, I thought it was really something that a weapon had its own identity, but this weapon gets extremely annoying. It cries, saying that I'm not paying attention to its needs, and now... Oh, please keep this a secret from the Polearm. I don't think it's a good idea to upset the weapon any more than I already have.",
		no = "Even if you decide to wait on your Job Advancement after reaching Lv. 60 and save your SP, you won't be able to assign the SP to 3rd job skills. Remember that!",
	},
	[21400] = {
		offer = {},
		accept = "How is the training going? I know you're busy, but please come to #b#m140000000##k immediately. The #b#p1201002##k has started to act weird again... But it's even weirder now. It's different from before. It's...darker than usual.",
		yes = "I have a bad feeling about this. Please come back here. I've never seen or heard #p1201002#, but I can sense the suffering it's going through. #bOnly you, the master of #p1201002#, can do something about it#k!",
		no = "I'm not joking! Something is seriously wrong... Something must have happened to #p1201002#!",
	},
} :: { [number]: CallBack }

-- Start script of 21200, 21300 and 21400 at Lilin: the polearm calls its master back
function aranJob.offerCallBack(npc: Npc, quest: Quest)
	local call = aranJob.callBacks[quest.id]
	if call == nil then
		error(`quest {quest.id} is not one of Lilin's calls back`)
	end
	for index, line in call.offer do
		if index == 1 then
			npc:sayNext(line)
		else
			npc:sayNextPrev(line)
		end
	end
	if not npc:askAccept(call.accept) then
		npc:sayOk(call.no)
		return
	end
	if quest.state == aran.kNotStarted and not quest:start() then
		return
	end
	npc:sayOk(call.yes)
end

-- The ends of 21200 (q21200e): the polearm's echo, and Maha speaks for the first time
function aranJob.finishRightfulOwner(npc: Npc, user: User, quest: Quest)
	local polearm = npc:speaker(aran.npc.giantPolearm)
	polearm:sayNext("Voom voom voom voom...")
	npc:sayNextPrev("#b(The #p1201001# is producing an undulating echo. But who is that boy standing over there?)#k", player)
	npc:sayNextPrev("#b(You've never seen him before. He doesn't look human.)#k", player)
	npc:sayNextPrev("Yo, Aran! Do you not hear me? I said, do you not hear me! Ugh, how frustrating!")
	npc:sayNextPrev("#b(Hm? Whose voice was that? It sounds like an angry boy...)#k", player)
	npc:sayNextPrev("Ugh, my only master had to end up trapped in ice for hundreds of years, abandoning me completely, and is now completely ignoring me.")
	npc:sayNextPrev("Who...are you?", player)
	npc:sayNextPrev("Aran? Do you hear me now? It's me! Don't you recognize me? I'm your weapon, #b#p1201002# the polearm#k!")
	npc:sayNextPrev("#b(...#p1201002#? A #p1201001# can talk?)#k", player)
	npc:sayNextPrev("What's with that suspicious look on your face? I know you've lost your memory, but did you forget about me, too? How could you?!")
	npc:sayNextPrev("I'm so sorry, but I can't remember a thing.", player)
	if not npc:askYesNo("Sorry doesn't cut it! Do you know how lonely and bored I was for hundreds of years? I don't care what it takes! Remember me! Remember me now!") then
		npc:sayOk("Ugh! Come back when you're ready to listen to me!")
		return
	end
	if not quest:complete() then
		return
	end
	npc:sayNext(`#b(The voice that claims to be #p1201002# the #p1201001# is yelling in frustration. You don't think this conversation is going anywhere. You better go talk to #p{aran.npc.lilin}# first.)#k`, player)
	user:warp(aran.field.mahaScene)
end

-- The end of 21201 (q21201e): Maha remembers his master and makes him a 2nd job Aran
function aranJob.finishMirrorOfDesire(npc: Npc, user: User, quest: Quest)
	if not aran.isCompleted(user, aran.quest.ultimateWeapon) then
		npc:sayOk("Do you still not remember me? How can you do this to me?")
		return
	end
	npc:sayNext("First you promise to defeat the Black Mage and make me a famous weapon, then you abandon me for hundreds of years, and now you're telling me you don't remember who I am? What the...?! Do you think I'll let you get away with that? You're the one who begged and pined for me!")
	npc:sayNextPrev("I did tell #p1203000# to make a polearm for me if I could prove my worth.", player)
	npc:sayNextPrev("After all that begging, shouldn't you treat me with a little more love and respect? Ya know, a weapon like me's rare and a wonderful thing. I am the ultimate #p1201001# that can help you defeat the Black Mage. How could you ditch me for hundreds of years...")
	npc:sayNextPrev("Hey, I never begged for you.", player)
	npc:sayNextPrev("What? You never begged for me? Ha! #p1203000# told me you got on your knees, begged for me in tears, and... Wait a sec. Aran! Did you just remember who I am?!")
	npc:sayNextPrev("Maybe a little bit...", player)
	npc:sayNextPrev("Aran, it is you! *Sniff sniff* Wait, *ahem* I didn't get emotional, it's just allergies. I know the Black Mage has stripped you of your abilities so you probably don't even have the strength to lift me... but at least you remember me! I'm glad that your memory's starting to return.")
	if not npc:askYesNo("Even though you've lost your memory, you're still my master. You endured some very tough training in the past, and I'm sure your body still remembers the skills that got you through those hard times. Alright, I'll restore your abilities!") then
		npc:sayOk("What? You don't want your abilities back? Talk to me when you come to your senses.")
		return
	end
	if not aran.advance(npc, user, quest, aran.job.aran2, aran.medal.inMemory) then
		return
	end
	npc:sayOk("Your level isn't what it used to be back in your glory days, so I can't restore all of your old abilities. But the few that I can restore should help you level up faster. Now hurry up and train so you can return to the old you.")
end

local function remindSigns(npc: Npc)
	npc:sayOk(`Bring me #b{aranJob.signCount} #t{aran.item.signOfAcceptance}#s#k. The #r#o{aran.mob.scarredBear}#s#k past the door to the west have them.`)
end

-- The start of 21202 (q21202s) at Sir Blacksmith: the test for the polearm he made long ago
function aranJob.offerUltimateWeapon(npc: Npc, quest: Quest)
	npc:sayNext("Hmm... What's a young person like you doing in this secluded place?")
	npc:sayNextPrev("I've come to get the best Polearm there is!", player)
	npc:sayNextPrev("The best Polearm? You should be able to purchase it in some town or other...")
	npc:sayNextPrev("I hear that you are the best blacksmith in all of Maple World! I want nothing less than a weapon made by you!", player)
	if not npc:askAccept("I'm too old to make weapons now, but... I do have a Polearm that I made way back when. It's still in excellent shape. But I can't give it to you because that Polearm is extremely sharp, so sharp it could even hurt its master. Do you still want it?") then
		npc:sayOk("A wise choice, maybe. That Polearm is not for the faint of heart.")
		return
	end
	if quest.state == aran.kNotStarted and not quest:start() then
		return
	end
	npc:sayOk(`Well, if you say so... I can't object to that. I'll tell you what. I'll give you a quick test, and if you pass it, the #p{aran.npc.giantPolearm}# is yours. Go through the door to the west and take on the #r#o{aran.mob.scarredBear}#s#k there. Your job is to bring back #b{aranJob.signCount} #t{aran.item.signOfAcceptance}#s#k.`)
end

-- The end of 21202 (q21202e): the Signs buy the polearm, and the vision ends at the Mirror Cave
function aranJob.finishUltimateWeapon(npc: Npc, user: User, quest: Quest)
	if not user:hasItem(aran.item.signOfAcceptance, aranJob.signCount) then
		remindSigns(npc)
		return
	end
	npc:sayNext("Oh, have you brought me the Signs of Acceptance? You're stronger than I thought! But more importantly, I am impressed with the amount of courage you displayed when you agreed to take this dangerous weapon without any hesitation. You deserve it. The #p1201001# is yours.")
	npc:sayNextPrev("#b(After a long time passed, #p1203000# handed you the #p1201001# which was carefully wrapped in cloth.)#k")
	if not npc:askYesNo("Here, this is #p1201002#, the Polearm you've asked for. Please take good care of it.") then
		npc:sayOk("Take your time. It is not a weapon to take lightly.")
		return
	end
	if not quest:complete() then
		remindSigns(npc)
		return
	end
	user:exchange({ [aran.item.signOfAcceptance] = -aranJob.signCount })
	user:warp(aran.field.poleArmScene)
end

local function leaveMirrorVision(npc: Npc, user: User, question: string)
	if npc:askYesNo(question) then
		user:warp(aran.field.mirrorCave, "in00")
	end
end

-- Sir Blacksmith (1203000) without the bulb: 21202 and the way back out of the vision
function aranJob.sirBlacksmith(npc: Npc, user: User)
	local quest = user:quest(aran.quest.ultimateWeapon)
	if quest.state == aran.kStarted then
		if user:hasItem(aran.item.signOfAcceptance, aranJob.signCount) then
			aranJob.finishUltimateWeapon(npc, user, quest)
			return
		end
		remindSigns(npc)
		return
	end
	if quest.state == aran.kNotStarted and quest:canStart() then
		aranJob.offerUltimateWeapon(npc, quest)
		return
	end
	if quest.state == aran.kCompleted then
		leaveMirrorVision(npc, user, "Please take care of Maha for me. Shall I show you the way back to the #m140030000#?")
		return
	end
	leaveMirrorVision(npc, user, "Haha, when will I ever get to find the rightful owner of Maha? Are you lost? Shall I show you the way back to the #m140030000#?")
end

-- Lilin points the way when Maha's quest of this job is not started yet
local function pointToLilin(npc: Npc)
	npc:sayOk(`#b(The #p{aran.npc.giantPolearm}# is humming strangely. Maybe #p{aran.npc.lilin}# knows what is going on.)#k`, player)
end

-- 21301 at Maha: the Red Jade was stolen, and the thief went to the harbor
function aranJob.offerCatchThatThief(npc: Npc, quest: Quest)
	npc:sayNext("There's a robber on this island! I don't know who it is, but the thief removed a #b#t4032312##k from my body! I'm sure the thief disguised himself as a penguin, so no one would notice him, and then he just walked right out with it!")
	npc:sayNextPrev("I kept screaming, but no one paid any attention, so that really got me frustrated. Worse, that girl #p1201000# kept trying to tie me up because I was making too much noise. Seriously, I can't deal with human beings.")
	if not npc:askAccept("Wait, we don't have much time. You must catch the thief before he leaves the island! He took the #t4032312# and headed towards the #bharbor#k. He was walking, as casually as could be, so I'm sure he is still on this island. Catch that thief for me!") then
		npc:sayOk("What? What?! You don't want to? I thought you said I have to look my best for you to use your skills, and now you're telling me this? No way! You must do this for me!")
		return
	end
	if quest.state == aran.kNotStarted and not quest:start() then
		return
	end
	npc:sayOk("Who's the thief? That's easy! Which bird loves gems? Crows of course! #r#o9001013##k's the thief!")
end

-- The end of 21300 at Maha (a plain act), then 21301
local function finishWeaponNeverLeaves(npc: Npc, user: User, quest: Quest)
	npc:sayNext("And where did YOU go off, leaving me behind? What? Training? Ah, you are Lv. 60! Ooooh! Quite the improvement from when you couldn't even hear my voice! No wait... that's not what I wanted to say!")
	if not quest:complete() then
		return
	end
	local thief = user:quest(aran.quest.catchThatThief)
	if thief.state == aran.kNotStarted and thief:canStart() then
		aranJob.offerCatchThatThief(npc, thief)
	end
end

-- The end of 21301 (q21301e): the crow is dead, but the jade is gone
function aranJob.finishCatchThatThief(npc: Npc, quest: Quest)
	if not quest:canComplete() then
		npc:sayOk("You still haven't captured #r#o9001013##k yet? He's probably headed toward the #bharbor#k, so maybe you'll find him there? Hurry up!")
		return
	end
	npc:sayNext("Did you slay the #o9001013#? Yippee! You're my master, indeed! Now, give me the Red Jade you found! I'll reattach it and... Wait, why aren't you saying anything? Don't tell me you didn't bring it back...")
	npc:sayNextPrev("What? You didn't bring the Red Jade?! Why not?! Did you forget?! Yikes, I never thought the Black Mage's curse would turn you into a dummy...")
	npc:sayNextPrev("No, I can't let this drive me to despair. Now more than ever, I must stay optimistic and alert. Argh...")
	if not quest:complete() then
		return
	end
	npc:sayOk("You can go back if you want, but I'm sure the thief has already fled the scene. You'll just have to make a new Red Jade. You've made one before, so you remember the required materials, don't you? So hurry it up.")
end

-- The end of 21302 (q21302e): the Red Jade restores the 3rd job
function aranJob.finishMakingRedJade(npc: Npc, user: User, quest: Quest)
	if not user:hasItem(aran.item.redJade) then
		npc:sayOk("A master who'd forgotten how to make a #b#t4032312##k...?! I can't believe I am owned by this 'hero.' No reason to dream, no reason to hope... *Sigh*")
		return
	end
	npc:sayNext("Oh, isn't that... Hey, did you remember how to make the Red Jade? You may be a dummy who has amnesia, but this is why I can't leave you. Now hurry, give me the gem!")
	if not npc:askYesNo("Okay, now that I have the power of Red Jade, I'll restore more of your abilities. Your level has gotten much higher since the last time we met, so I'm sure I can work my magic a bit more this time!") then
		npc:sayOk("What are you waiting for? Hand it over!")
		return
	end
	if not aran.advance(npc, user, quest, aran.job.aran3, aran.medal.inMisery) then
		return
	end
	user:removeItem(aran.item.redJade, 1)
	npc:sayOk("Please get back all of your abilities soon. I want to explore with you like we did in the good old days.")
end

-- The start of 21303 (q21303s) at Tititi: the thief took the yeti's gem
function aranJob.offerFriendshipWithYeti(npc: Npc, quest: Quest)
	npc:sayNext("*Sob sob* #p1203001# is sad. #p1203001# is mad. #p1203001# cries. *Sob sob*")
	npc:sayNextPrev("Wh...What's wrong?", player)
	npc:sayNextPrev("#p1203001# made gem. #bGem as red as apple#k. But #rthief#k stole gem. #p1203001# no longer has gem. #p1203001# is sad...")
	npc:sayNextPrev("A thief stole your red gem?", player)
	if not npc:askAccept("Yes, #p1203001# wants gem back. #p1203001# reward you if you find gem. Catch thief and you get reward.") then
		npc:sayOk("Yeti sad. Yeti hate thieves.")
		return
	end
	if quest.state ~= aran.kStarted and not quest:start() then
		return
	end
	npc:sayOk("The thief went that way! Which way? Hold on...eat with right hand, not left hand... #bLeft#k! He went left! Go left and you find thief.")
end

local function leaveCliff(npc: Npc, user: User, question: string)
	if npc:askYesNo(question) then
		user:warp(aran.field.mirrorCave, "in00")
	end
end

-- Tititi (1203001) without the bulb: 21303, its act swaps the stolen jade, and the way back out
function aranJob.tititi(npc: Npc, user: User)
	if user:hasItem(aran.item.redJade) then
		leaveCliff(npc, user, "Yeti thanks you. Take gem to your talking stick. Yeti show you way home?")
		return
	end
	local quest = user:quest(aran.quest.friendshipWithYeti)
	if quest.state == aran.kStarted then
		if not quest:canComplete() then
			npc:sayOk("Still no catch thief? Thief went left. Find thief and give me gem.")
			return
		end
		if not npc:askYesNo("You find gem?") then
			npc:sayOk("Still no catch thief? Thief went left. Find thief and give me gem.")
			return
		end
		if not user:canExchange({ [aran.item.stolenRedJade] = -1, [aran.item.redJade] = 1 }) then
			npc:sayOk("Make room in your Etc inventory first. Yeti has gem for you.")
			return
		end
		if not quest:complete() then
			return
		end
		npc:sayNext("Wow! It Yeti Gem! #p1203001# see really red gem! You amazing!")
		leaveCliff(npc, user, "Yeti happy Yeti saw red gem. I give you gem now. Ha ha ha. Bye bye. Yeti show you way home?")
		return
	end
	if quest:canStart() then
		aranJob.offerFriendshipWithYeti(npc, quest)
		return
	end
	leaveCliff(npc, user, "Yeti sad. Yeti hate thieves. Yeti show you way home?")
end

-- The start of 21401 (q21401s): Maha's rage, fought in a private Battle Against Maha
function aranJob.offerTamingThePolearm(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Why do I look like this, you ask? I don't want to talk about it, but I suppose I can't hide from you since you're my master...")
	npc:sayNextPrev("While you were trapped inside ice for hundreds of years, I, too, was frozen. It was a long time to be away from you. That's when the seed of darkness was planted in my heart.")
	npc:sayNextPrev("But since you awoke, I thought the darkness had gone away. I thought things would return to the way they were, but I was mistaken.")
	if not npc:askAccept("Please, Aran. Please stop me from becoming enraged. Only you can control me. It's out of my hands now. Please do whatever it takes to #rstop me from going berserk#k!") then
		npc:sayOk("Ahhh... Please hurry... I don't know how much longer I can hold it back...")
		return
	end
	if quest.state == aran.kNotStarted and not quest:start() then
		return
	end
	user:createInstance(aranJob.event.maha, aran.field.battleAgainstMaha)
end

-- The end of 21400 at Maha (a plain act), then 21401
local function finishWeaponStartsAFight(npc: Npc, user: User, quest: Quest)
	npc:sayNext("Ahhh...")
	npc:sayNextPrev("Aren't you... Aran? What are you doing here? I see... So that cocky little girl brought you here. I warned her not to...")
	if not quest:complete() then
		return
	end
	local taming = user:quest(aran.quest.tamingThePolearm)
	if taming.state == aran.kNotStarted and taming:canStart() then
		aranJob.offerTamingThePolearm(npc, user, taming)
	end
end

-- The end of 21401 (q21401e): the rage is tamed, and Maha restores the 4th job
function aranJob.finishTamingThePolearm(npc: Npc, user: User, quest: Quest)
	if not quest:canComplete() then
		if npc:askYesNo("Ahhh... you couldn't handle it? Then try again. Shall I take you back, so you can stop me from going berserk?") then
			user:createInstance(aranJob.event.maha, aran.field.battleAgainstMaha)
		end
		return
	end
	npc:sayNext("Thank you, Aran. If it weren't for you, I would have become enraged and who knows what could have happened. Thank you NOT! It's only your duty as my master...")
	if not npc:askYesNo("Anyways, I just noticed how high of a level you've reached. If you were able to control me in my state of rage, I think you're ready to handle more abilities.") then
		npc:sayOk("Hmph. Come back when you're ready, then.")
		return
	end
	if not aran.advance(npc, user, quest, aran.job.aran4, aran.medal.inHope) then
		return
	end
	npc:sayNext("Your skills have been restored. Those skills have been dormant for so long that you'll have to re-train yourself, but you'll be as good as new once you complete your training.")
	npc:sayNextPrev("Even with all that, however, you still have a long way to go until you return to the old you.")
end

-- 21500 at Maha (a plain act): Hero's Echo and Aran the Hero
local function weaponAcknowledges(npc: Npc, user: User, quest: Quest)
	if not user:canExchange({ [aranJob.heroMedal] = 1 }) then
		npc:sayOk("Make room in your Equip inventory first. I have something for you.")
		return
	end
	npc:sayNext("We spent a few hundred years apart thanks to the Black Mage, and it was hard to recognize you when you first emerged from the ice. You weren't the hero I remembered; instead, you were just another person who couldn't even handle the #p1201001#. Worst of all, you didn't even remember me. Unforgivable.")
	npc:sayNextPrev("But as time went by, you changed. You diligently leveled up, and I saw that you were trying your hardest to remember me. That's when I knew... You may have drastically changed, but you're still Aran. The old you is still inside.")
	if not npc:askYesNo("You may have yet to retrieve all your memories, but your abilities are almost on par with your old self, I'd say. As proof, there's a skill that you can now use, and that's the reason why I brought you here.") then
		npc:sayOk("Hmph. Come back when you want to hear it.")
		return
	end
	if not quest:complete() then
		return
	end
	npc:sayOk("The skill's called #bHero's Echo#k. It's the perfect skill for someone with the role of the protector, which is exactly what you were when you faced the Black Mage. I want you to put that power to good use again, because it's perfect for you.")
end

local function mahaAt2100(npc: Npc, user: User): boolean
	local rightfulOwner = user:quest(aran.quest.rightfulOwner)
	if rightfulOwner.state == aran.kStarted then
		aranJob.finishRightfulOwner(npc, user, rightfulOwner)
		return true
	end
	local mirror = user:quest(aran.quest.mirrorOfDesire)
	if mirror.state == aran.kStarted then
		if aran.isCompleted(user, aran.quest.ultimateWeapon) then
			aranJob.finishMirrorOfDesire(npc, user, mirror)
			return true
		end
		npc:sayOk("Do you still not remember me? How can you do this to me? Look into the #bMirror of Desire#k in the #m140030000#, west of town!")
		return true
	end
	if user.level >= advancement.secondJobLevel and rightfulOwner.state == aran.kNotStarted then
		pointToLilin(npc)
		return true
	end
	return false
end

local function mahaAt2110(npc: Npc, user: User): boolean
	local neverLeaves = user:quest(aran.quest.weaponNeverLeaves)
	if neverLeaves.state == aran.kStarted then
		finishWeaponNeverLeaves(npc, user, neverLeaves)
		return true
	end
	local thief = user:quest(aran.quest.catchThatThief)
	if thief.state == aran.kStarted then
		aranJob.finishCatchThatThief(npc, thief)
		return true
	end
	if thief.state == aran.kNotStarted and thief:canStart() then
		aranJob.offerCatchThatThief(npc, thief)
		return true
	end
	local redJade = user:quest(aran.quest.makingRedJade)
	if redJade.state == aran.kStarted then
		aranJob.finishMakingRedJade(npc, user, redJade)
		return true
	end
	if thief.state == aran.kCompleted then
		npc:sayOk(`You'll just have to make a new #t{aran.item.redJade}#. Ask #p{aran.npc.lilin}# if you forgot how. Hurry it up!`)
		return true
	end
	if user.level >= advancement.thirdJobLevel and neverLeaves.state == aran.kNotStarted then
		pointToLilin(npc)
		return true
	end
	return false
end

local function mahaAt2111(npc: Npc, user: User): boolean
	local fight = user:quest(aran.quest.weaponStartsAFight)
	if fight.state == aran.kStarted then
		finishWeaponStartsAFight(npc, user, fight)
		return true
	end
	local taming = user:quest(aran.quest.tamingThePolearm)
	if taming.state == aran.kStarted then
		aranJob.finishTamingThePolearm(npc, user, taming)
		return true
	end
	if taming.state == aran.kNotStarted and taming:canStart() then
		aranJob.offerTamingThePolearm(npc, user, taming)
		return true
	end
	if user.level >= advancement.fourthJobLevel and fight.state == aran.kNotStarted then
		pointToLilin(npc)
		return true
	end
	return false
end

local function mahaAt2112(npc: Npc, user: User): boolean
	local acknowledges = user:quest(aran.quest.weaponAcknowledges)
	if acknowledges.state == aran.kNotStarted and acknowledges:canStart() then
		if not acknowledges:start() then
			return false
		end
	end
	if acknowledges.state == aran.kStarted then
		weaponAcknowledges(npc, user, acknowledges)
		return true
	end
	return false
end

-- Maha (1201002) without the bulb: every quest end he owns, the Maha re-entry and 21500
function aranJob.maha(npc: Npc, user: User)
	local handled = false
	if user.job == aran.job.aran1 then
		handled = mahaAt2100(npc, user)
	elseif user.job == aran.job.aran2 then
		handled = mahaAt2110(npc, user)
	elseif user.job == aran.job.aran3 then
		handled = mahaAt2111(npc, user)
	elseif user.job == aran.job.aran4 then
		handled = mahaAt2112(npc, user)
	end
	if not handled then
		npc:sayOk("What kind of owner are you...")
	end
end

return aranJob
