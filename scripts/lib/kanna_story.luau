--!strict
-- The Kanna story from the prologue to the 2nd job: scenes, quest talks and the NPC steps of 57400-57458
local direction = require("lib/direction")
local kanna = require("lib/kanna")
local questTalk = require("lib/quest_talk")
local sengoku = require("lib/sengoku")

local story = {}

export type Line = questTalk.Line

local me = questTalk.me
local by = questTalk.by
local say = questTalk.say

local function haku(text: string): Line
	return { text = text, speaker = kanna.npc.haku }
end

-- Every line as Next; an ask or a closing line follows
function story.talk(npc: Npc, lines: { Line })
	questTalk.lead(npc, lines)
end

-- The last line has OK
function story.close(npc: Npc, line: Line)
	questTalk.close(npc, line)
end

local notNow = me("#b(I can't do this right now.)#k")
local makeRoom = me("#b(I should make room in my inventory first.)#k")

local voice: questTalk.Voice = {
	notNow = notNow,
	makeRoom = makeRoom,
}

type Pages = { questTalk.Page }

local function once(line: Line?): Pages?
	return if line ~= nil then { line } else nil
end

-- The talk, an accept, the quest started, then the closing line
local function offer(lines: Pages, question: Line, decline: Line, accepted: Line?): questTalk.Offer
	return { lines = lines, question = question, decline = decline, after = once(accepted) }
end

-- A talk with no question: the quest starts on its last line
local function begin(lines: Pages, closing: Line?): questTalk.Offer
	return { lines = lines, after = once(closing) }
end

-- The demand checked, the talk, the quest completed with its act, then the items the script gives
local function done(notYet: Line, lines: Pages, closing: Line?, gifts: { [number]: number }?): questTalk.Finish
	return { notYet = notYet, lines = lines, closing = once(closing), gifts = gifts }
end

local q = kanna.quest

-- The inline talks of the steps, by quest
local talk: { [number]: questTalk.Lines } = {}
local handlers = questTalk.handlers(talk, voice)
local start = handlers.start
local finish = handlers.finish

-- The start and end scripts of the steps that only talk
story.start = start
story.finish = finish

local function balloons(user: User, scene: kanna.PrologueScene)
	local first = scene.first
	local last = scene.last
	if first == nil or last == nil then
		return
	end
	for index = first, last do
		direction.balloon(user, `{kanna.balloonPath}{index}`, kanna.balloonMs)
		user:delay(kanna.balloonMs)
	end
end

-- A prologue field: a new Kanna goes into its copy, then the field's scene and the next field
function story.prologueScene(user: User, field: Field)
	if user.job ~= kanna.job.kannaJr then
		return
	end
	kanna.ensureMarker(user)
	kanna.enterSolo(user, field.id, kanna.event.prologue)
	local scene = kanna.prologue[field.id]
	if scene == nil then
		return
	end
	direction.begin(user)
	local text = scene.text
	if text ~= nil then
		user:screenEffect(text)
		user:delay(kanna.textMs)
	end
	balloons(user, scene)
	direction.finish(user)
	local message = scene.message
	if message ~= nil then
		user:progressMessage(message)
	end
	local nextField = scene.next
	if nextField ~= nil then
		user:warp(nextField)
	end
end

-- The Altar (9131011) in the Western Wing: the ritual is broken and the light takes Kanna away
function story.breakAltar(npc: Npc, user: User)
	if user.job ~= kanna.job.kannaJr or user.instanceId == kanna.kSharedInstance then
		npc:sayOk("A cold, empty altar. Whatever ritual was performed here is over.")
		return
	end
	story.talk(npc, {
		me("This is it, Ranmaru's altar. The demon king's ritual draws its power from this seal."),
		haku("Then break it already! I can feel my fur standing on end."),
	})
	if not npc:askYesNo("#b(Break the altar's seal and stop the ritual?)#k", { playerSpeaks = true }) then
		story.close(npc, me("#b(I have to stop this ritual before it's too late...)#k"))
		return
	end
	direction.begin(user)
	user:screenEffect(kanna.ritual.circle)
	user:delay(kanna.magicCircleMs)
	user:screenEffect(kanna.ritual.text)
	user:delay(kanna.textMs)
	user:screenEffect(kanna.ritual.broken)
	user:delay(kanna.magicCircleMs)
	direction.finish(user)
	user:warp(kanna.ritual.next)
end

-- Unfamiliar Hillside, 807040000: a new Kanna wakes up as a level 10 Kanna (4200)
function story.wakeUp(user: User)
	kanna.ensureMarker(user)
	if user.job ~= kanna.job.kannaJr then
		return
	end
	direction.begin(user)
	user:playVideo("JPKanna.avi")
	kanna.growTo(user, kanna.kFirstJobLevel)
	if not user:setJob(kanna.job.kanna1) then
		log(`[Kanna] character {user.id} could not become job {kanna.job.kanna1}`)
	end
	user:resetAp("int")
	direction.finish(user)
end

-- 57400 Unfamiliar Hillside, q57400s: Haku wakes Kanna up
talk[q.unfamiliarHillside] = {
	start = begin({
		haku("Kanna, wake up! Wake up already!"),
		me("Ugh... Where am I? I fought Ranmaru to stop the ritual, then destroyed the altar... But then what?"),
		haku("Don't ask me! I was resting my eyes. Why don't you ask that guy over there? He looks familiar."),
	}, me("#b(That's #p9130082#. He'll know what happened.)#k")),
	finish = done(say("You're awake. Good."), {
		say("Kanna! Get your legs about you, we have work to do. Oh that's right... You don't know what happened yet. So pay attention. I won't repeat this. Repeat: I will NOT repeat this."),
	}),
}

-- 57401 Zipangu's World at Kanetsugu (9130082), Quest.wz Say
talk[q.zipangusWorld] = {
	start = offer({
		say("As you know, there was a raid at Honnou-ji. By the time the alliance showed up, it was a scene of utter chaos. Nobunaga was fighting someone, but we couldn't tell who amid the madness."),
		say("You stopped Nobunaga's ritual. I hope you remember that part because it was fine work on your part. Good job. But we were shocked to find that it was Akechi Mitsuhide's men fighting Oda's army. They revolted from within, turned on their own kind like animals!"),
		say("The fierce battle raged for hours. But before Akechi could reach Nobunaga, a sizzling beam of light erupted from Honnou-ji Temple and something extraordinary happened."),
		say("The light enveloped us, seeped right into our minds, and everything went dark. When color returned to the world, we found ourselves in this unfamiliar place filled with strange creatures. Even the physics are different here."),
	}, say("It's a lot to process. Try to let it sink in."), say("The light scattered everyone. The others are all over the place. Some may even be in a different time for all I know.")),
	finish = done(say("Take your time. It's a lot to take in."), {
		say("I got here a few days ago, and I found you while I was searching for Kenshin-Daimyo. A world without Master Kenshin is like a world without air."),
	}, say("Anyway, I'm glad you landed so close by. Those of us who arrived first set up a base on top of this hill. Why don't you head up and get accustomed to this place?")),
}

-- 57402 Fresh Start, q57402s and q57402e (Kanetsugu 9130083): the potions and Yin and Yang
talk[q.freshStart] = {
	start = begin({
		me("An extraordinary event... talk of another world... Nothing makes sense."),
		haku("The crazy guy had a point. This certainly isn't Japan. There isn't a blade of grass I don't recognize in Japan."),
		me("Could interrupting the ritual have caused this? What do you think happened to Haruaki and Princess Sakuno?"),
		haku("No need to blame yourself. For now, we should check out that new base Kanetsugu mentioned. They might have food. Or comfy beds."),
	}, me("#b(I'll follow #p9130082# east to the new base.)#k")),
}

local freshStartPotions = {
	[kanna.item.redPotion] = 100,
	[kanna.item.bluePotion] = 100,
}

function story.freshStartFinish(npc: Npc, user: User, quest: Quest)
	questTalk.finishLines(npc, user, quest, done(say("The base is just ahead."), {
		say("This is the new base, Momijigaoka. Mouri, a prominent member of the alliance, gathered the first to arrive in this new world and established a group."),
		me("Momijigaoka... Autumn's blood-red leaves. A fitting name."),
		say("Mouri wouldn't have it any other way. Go see him inside the stronghold. He has plans for you."),
	}, say("I must continue searching for Kenshin-Daimyo. Take these. You'll need them in this world."), kanna.withMedal(user, freshStartPotions, kanna.medal.yinAndYang)), voice)
end

-- 57403 Powerless, q57403s and q57403e at Mouri (9130008)
function story.powerlessStart(npc: Npc, user: User, quest: Quest)
	story.talk(npc, {
		say("Ah, you will..."),
		me("I'm Kanna, Tsuchimikado Haruaki's star pupil. I believe we met briefly during the Honnou-ji raid."),
		say("You dare invite yourself into Momijigaoka? This is a sacred place, a slice of Japan. My sons and I didn't toil for days to build fortifications just to have a blundering fool treat the place with disrespect."),
		me("Excuse me? Kanetsugu sent me here, but obviously I have the wrong person."),
	})
	if not npc:askYesNo("You are the one Kanetsugu spoke of? No, no. Don't leave. I may need your help. First, show me you can still move normally. The workings of this world are... different.") then
		story.close(npc, say("Then leave. I have no time for idle visitors."))
		return
	end
	if not quest:start() then
		story.close(npc, notNow)
	end
end

talk[q.powerless] = {
	finish = done(say("Well? Move!"), {
		me("What's this? My legs feel like jelly. And I can't feel an ounce of energy flowing through me."),
		haku("You suddenly notice this now? Perhaps you're too slow to be of help."),
		say("You don't feel the energy because it's not here. This place is completely different than Japan."),
		me("How am I supposed to regain my strength?"),
	}, say("Ah, the first sensible sentence out of your mouth! You train, my dear.")),
}

-- 57404-57406 Adaptation 1-3 at Mouri, Quest.wz Say: the dojos behind the in00 portal
local function adaptationOffer(text: string, accepted: string): questTalk.Offer
	return offer({ say(text) }, say(accepted), say("Come back when you're ready to train."))
end

local function adaptationFinish(notYet: string, lines: { string }): questTalk.Finish
	local said: Pages = { say("You returned. That's a start.") }
	for index = 1, #lines - 1 do
		table.insert(said, say(lines[index]))
	end
	return done(say(notYet), said, say(lines[#lines]))
end

talk[q.adaptation1] = { start = adaptationOffer(
	"You will find our temporary training grounds lacking, but worthy enough for your purposes.",
	"Perhaps you can prove your usefulness by defeating #r10 of my #o9421508#s#k in the #bTraining Dojo 1#k. The dojo is through the portal at the left of the town."
) }
talk[q.adaptation1].finish = adaptationFinish("I thought I had made myself clear. Ten #o9421508#s in the Training Dojo. Go.", {
	"You need more training if you're to be of any substantial help towards my cause.",
})
talk[q.adaptation2] = { start = adaptationOffer(
	"I don't care how tired you are right now. Move on to the next lesson.",
	"Go to the next Training Dojo and battle the stronger familiars, the #r#o9421509#s#k. And do try to look presentable while you do it."
) }
talk[q.adaptation2].finish = adaptationFinish("I would like you to destroy... 20 of the #o9421509#s. Bring me their heads if you'd like.", {
	"Ah, your body. It's fine... I mean it's looking better... I mean you look strong.",
})
talk[q.adaptation3] = { start = adaptationOffer(
	"What I mean to say is that you've improved. But not enough! Someone who trained with the great Onmyouji, Haruaki, should have higher standards. Just get stronger.",
	"Take down #r30 of the #o9421510#s#k stationed in #bTraining Dojo 3#k. They will be much stronger."
) }
talk[q.adaptation3].finish = adaptationFinish("Are the #o9421510#s in Training Dojo 3 too strong for you? I should not be surprised...", {
	"I suppose you're proud of yourself, having turned my training dummies into horse feed.",
	"Take time to prepare for the battles ahead. The enemies will be fighting back this time.",
})

-- 57407 Dark Times, q57407s and q57407e from the quest window: the potions
local darkTimesGifts = {
	[kanna.item.orangePotion] = 100,
	[kanna.item.bluePotion] = 100,
}

talk[q.darkTimes] = {
	start = begin({
		me("Motonari's training helped a little, but it's still not enough. Who knows what enemies I'll face in this new world?"),
		haku("Cheer up. Moping doesn't suit you. It doesn't suit me either, and I'm the one who has to watch."),
	}, me("#b(This is no time for dark thoughts. It's time to move on.)#k")),
	finish = done(me("#b(Not yet...)#k"), {
		me("I won't stop here. I'll get my strength back, whatever it takes."),
	}, haku("That's the spirit. Here, I found these lying around. Don't ask where."), darkTimesGifts),
}

-- 57408 Blind and Battered 1, q57408s at Mouri: the end is the Quest.wz act
talk[q.blindAndBattered1] = {
	start = offer({
		say("There you are. Oda reconnaissance was sighted near Momijigaoka."),
		say("Quickly dispose of the reconnaissance team on #b#m807010000##k and retrieve their #b#t4033272#s#k before Momijigaoka is discovered!"),
	}, say("Defeat #r30 #o9421511#s#k and bring me #b10 #t4033272#s#k. Will you go?"), say("Not everyone is disciplined enough to adapt to a new world so quickly."), say("Maple Hill Road 1 is just east of Momijigaoka. Go.")),
	finish = done(say("#m807010000# is crawling with #o9421511#s. I need you to take out 30 of them and grab 10 #t4033272#s."), {
		say("Did you strike fear in the hearts of the enemy?"),
		say("Oh, wow! You actually survived! That should keep Momijigaoka safe for now. Oda's Army must not be used to this new world either."),
		say("Good work. Return to Momijigaoka and take a break."),
	}, say("Those #t4033272#s contain some interesting info. You should take a look at the #b#t2430824##k.")),
}

-- 57481 Three Ninjas at Mouri: a lost Ninja Spy Journal is given again by the Quest.wz start act
function story.threeNinjasOffer(npc: Npc, user: User, quest: Quest)
	story.talk(npc, {
		say("Lost the #b#t2430824##k already? Hmph. Luckily for you, I made a copy. I transcribed it myself."),
	})
	if not quest:start() then
		story.close(npc, makeRoom)
		return
	end
	if quest.state == kanna.kStarted then
		quest:complete()
	end
	story.close(npc, say("Try not to lose it this time."))
end

-- 57409 Blind and Battered 2, q57409s and q57409e at Mouri
talk[q.blindAndBattered2] = {
	start = offer({
		say("Your first battle in this world went off without a hitch. And Kanetsugu is back! He was quite successful."),
	}, say("You need to step it up and completely block the enemy's scouting. Defeat #r30#k more #r#o9421511#s#k."), say("Then sit there and watch Kanetsugu do all the work."), say("Go back to #b#m807010000##k.")),
	finish = done(say("Are the scouts too much for you?"), {
		say("Better. Much better."),
	}, say("Still, there might be more scouts out there. Somebody must be commanding them.")),
}

-- 57410 Blind and Battered 3, q57410s from the quest window and q57410e at Kenshin (9130085): 2574 EXP
talk[q.blindAndBattered3] = {
	start = begin({
		me("There still might be scouts out there. There should be a superior who commands them."),
		haku("Then let's find the boss and bite him. Figuratively. Mostly."),
	}, me("#b(I'll search #m807010100# for the commander.)#k")),
}

-- Quest.wz 57410 rewardSummary: 2,574 EXP, with no act
local blindAndBattered3Exp = 2574

function story.blindAndBattered3Finish(npc: Npc, user: User, quest: Quest)
	questTalk.finishLines(npc, user, quest, done(say("Who goes there?"), {
		say("Halt! One more step and I'll have your nose."),
		me("Kenshin-Daimyo! It's me, Kanna!"),
		say("Kanna? Then this cursed place has taken you too."),
	}), voice)
	if quest.state == kanna.kCompleted then
		user:gainExp(blindAndBattered3Exp, true)
	end
end

-- 57411 Blind and Battered 4, q57411s and q57411e at Kenshin (9130085)
talk[q.blindAndBattered4] = {
	start = offer({
		say("I have no interest in talking on the battlefield. It's a place of battle after all."),
	}, say("If you want my ear, defeat #r50 #o9421512#s#k here first."), say("Then do not waste my time."), say("Show me your worth.")),
	finish = done(say("I thought you'd be ready for at least 50 scouts by now. Perhaps not?"), {
		say("Hmph. You fight well for an Onmyouji."),
		say("Very well, we will talk. But remember, there are still enemies to slay."),
	}, say("Let us return to Momijigaoka together.")),
}

-- 57412 Echigo's Dragon, q57412s at Kenshin (9130009) and q57412e at Mouri: the potions
local echigosDragonGifts = {
	[kanna.item.whitePotion] = 100,
	[kanna.item.manaElixir] = 100,
}

talk[q.echigosDragon] = {
	start = offer({
		say("So this is Momijigaoka. Shingen and his vassal Yukimura are here as well, I hear."),
	}, say("Tell me everything that has happened, then report to Motonari."), say("Then I will ask Motonari myself."), say("Motonari requests your presence.")),
	finish = done(say("Speak with Kenshin first."), {
		say("Kenshin, Kanetsugu, Shingen and Yukimura, all here. The alliance is regaining its strength little by little."),
	}, say("Now if there was only a talented leader to helm the group... Take these, you will need them."), echigosDragonGifts),
}

-- 57413 Commanding Aura at Mouri, Quest.wz Say, then q57413e from the quest window
talk[q.commandingAura] = {
	start = offer({
		say("Kanna, our base has been exposed to the enemy. It seems your paltry efforts weren't enough."),
		say("Nobunaga's full army has yet to arrive, but he has plenty of strong soldiers stationed just outside Momijigaoka. Once his main force arrives, he will sweep over Momijigaoka like a tempest."),
	}, say("We will not wait for the enemy to attack. We will deal the first strike. Cast a spell to raise the allies' morale. This is your task, Kanna."), say("We cannot wait for the enemy to establish a base. This mission is critical to our success."), say("Good. Prepare yourself.")),
	finish = done(me("#b(Not yet...)#k"), {
		me("O spirits of this new land, lend your strength to our allies!"),
		haku("Kanna... Do you feel that? There's a remarkable aura not far away."),
		me("It feels... familiar."),
	}, haku("It's coming from Momijigahara. Let's go!")),
}

-- 57414 Aura's Origin 1, q57414s and q57414e from the quest window
talk[q.aurasOrigin1] = {
	start = begin({
		me("Why does the aura feel so familiar?"),
		haku("It's almost unbearably powerful in Momijigahara. It must come from somewhere close."),
	}, me("#b(I'll defeat #r50 #o9421513#s#k#b in #m807020000# and search for it.)#k")),
	finish = done(me("#b(The #o9421513#s are still in my way.)#k"), {
		me("The aura's source wasn't among the Oda infantry."),
	}, haku("It's got to be close... Deeper in the enemy camp, maybe.")),
}

-- 57415 Aura's Origin 2: started from the quest window, q57415e from the quest window
talk[q.aurasOrigin2] = {
	finish = done(me("#b(I need to defeat the #o9421514#s and find the source of the aura.)#k"), {
		me("As expected, a commander was the source of the aura. And he clutched this... a white foxtail."),
		haku("Hey, that looks like... No, it couldn't be."),
	}, me("#b(Motonari might know something about this foxtail.)#k")),
}

-- 57417 Fox Tail Mystery, q57417s at Mouri and q57417e at Haruaki (9130010)
talk[q.foxTailMystery] = {
	start = offer({
		me("Motonari, do you know anything about this foxtail?"),
		say("A Cloud Foxtail. Other warriors found them during the battle as well."),
	}, say("Gather them and see what they hide. Isn't that Tsuchimikado's specialty?"), say("Suit yourself."), say("Isn't that Tsuchimikado?")),
	finish = done(say("The foxtails called me here, it seems."), {
		me("Master Haruaki! You're safe!"),
		say("Kanna! As you gathered the foxtails, they summoned me to you. Though I have no idea why."),
	}, haku("Hmm. Or is he hiding something?")),
}

-- 57418 Picking up the Pieces, q57418s and q57418e at Haruaki
talk[q.pickingUpThePieces] = {
	start = offer({
		me("Master, what happened at Honnou-ji?"),
		say("I'll tell you all I know. The goal of the alliance is becoming clear."),
	}, say("Listen well. Then I have something to tell you privately."), say("When you're ready, then."), say("Tsuchimikado must have something to say.")),
	finish = done(say("Have you been listening?"), {
		say("Princess Sakuno will be in danger if Oda attempts to enact the ritual once again."),
	}, say("Keep training to regain your power so you can protect her.")),
}

-- 57419 Native Help at Haruaki, Quest.wz Say, ended at Kino Konoko (9110002)
talk[q.nativeHelp] = {
	start = offer({
		say("Kanna! How's the new world treating you? You're looking a little...out of sorts. Have you not been eating your vegetables?"),
		say("It's obvious that we don't have the strength to take on Nobunaga in a head-on battle. But if Oda's Army can get used to this place, we can too."),
	}, say("Are you up for a little journey? You can travel the world, regain your strength and make some powerful allies!"), say("Are you almost ready? No one here has juiced in days. I think I feel my skin flaking off!"), say("You'll find a town with inhabitants to the south of #b#m807020100##k. The enemy has most likely created a pathway to get to it.")),
	finish = done(say("Welcome to the Mushroom Shrine."), {
		say("Welcome to the Mushroom Shrine. How can I help you? Oh! Please don't step on that spot. I just swept it."),
	}),
}

-- 57420 First Contact, q57420s and q57420e at Kino Konoko
talk[q.firstContact] = {
	start = offer({
		me("I'm Kanna. My friends and I came from another world, and we're looking for allies against Oda Nobunaga."),
		say("Oh my. All these new armies have the residents of the Mushroom Shrine so worried."),
	}, say("Will you hear what I know about this world?"), say("Come back anytime. Just mind the floor."), say("Then listen closely.")),
	finish = done(say("Where was I?"), {
		say("I'm just a shamaness who works at the shrine. But this world is called Maple World, and Empress Cygnus of Ereve protects it."),
		say("Ride the World Tour from the Mushroom Shrine to Victoria Island, then take the ship to Ereve from Victoria Island."),
	}, say("Speak with #b#p1101002##k there. He'll know what to do.")),
}

-- 57421 To Ereve, ended at Neinheart (1101002), Quest.wz Say
talk[q.toEreve] = {
	finish = done(say("I'm busy."), {
		say("Huh? Who are you? You came to see the Empress?"),
	}),
}

-- 57427 Audience with the Empress, q57427s at Neinheart, ended at Cygnus (1101000), Quest.wz Say
talk[q.audienceWithTheEmpress] = {
	start = offer({
		say("Hersha already sent me her report. You claim Oda Nobunaga's army stands behind the monster disturbances?"),
		me("I've seen it myself. Nobunaga's influence is spreading."),
		say("Then I apologize for my lack of manners. This is a matter for the Empress herself."),
	}, say("Will you meet Empress Cygnus in person and ask for her help?"), say("Then I will keep the report to myself for now."), say("The Empress is with Shinsoo over to the right. Please mind your manners.")),
	finish = done(say("Please speak with Neinheart first."), {
		say("Welcome to Ereve. Neinheart told me everything. It can't be easy to carry out Neinheart's grueling requests on a strange world, but you've put all of our minds at ease."),
		say("According to reports from Hersha and others, Nobunaga and his army were behind the monster disturbances. Some reports even say that Nobunaga conspires to ally with the nefarious Black Wings."),
		say("I already got in touch with Athena Pierce in Henesys, and I'll reach out to other heroes all around Maple World. Would you deliver the message to your people?"),
	}, say("I hope that we can work together to bring peace to Maple World and your people.")),
}

-- 57428 Scaling the El Nath Mountains, q57428s (Neinheart, auto), ended at Kanetsugu (9130092) in Orbis
talk[q.scalingTheElNathMountains] = {
	start = begin({
		say("Kanna, a word. There have been signs of the Oda Army in the El Nath Mountains."),
		say("Go to #b#m200000000##k, then go down through the tower to reach #b#m211000000##k."),
	}, say("Report back on what you find.")),
	finish = done(say("You should hurry to Ereve."), {
		say("Kanna?"),
		me("Kanetsugu! What are you doing all the way up here?"),
	}),
}

-- 57429 To Each His Own, q57429s at Kanetsugu (9130092), ended at Alcaster (2020005)
talk[q.toEachHisOwn] = {
	start = offer({
		say("Haruaki is gathering information from all over Maple World. I'm on my way to explore Aqua Road."),
	}, say("You should go to #b#m211000000##k and meet #b#p2020005##k. He may know something."), say("As you wish."), say("Be careful. The cold up there bites.")),
	finish = done(say("What brings you to El Nath?"), {
		say("Hm? I haven't seen you before. What do you want with me?"),
	}),
}

-- 57433 Fact or Fiction, q57433s and q57433e at Alcaster: the Secret Place behind El Nath's in99 portal
talk[q.factOrFiction] = {
	start = offer({
		say("Strangers in odd clothing passed by Ice Valley II. And I saw some of them slip into a hidden place right here in town."),
		me("Oda's men... It could be Ranmaru!"),
	}, say("The hidden door is near me, by the El Nath Market. Will you investigate?"), say("Then I'll keep my eyes open."), say("The door is right beside me. Be careful.")),
	finish = done(say("The suspicious people you're looking for went through the door beside me. You better hurry."), {
		me("It wasn't Ranmaru, but Nobunaga definitely had something to do with this. And the Black Wings are in on it too."),
		say("A conspiracy between Nobunaga and the Black Wings... That is grave news indeed."),
	}, say("You should report back to Momijigaoka quickly.")),
}

-- 57434 Deepening Suspicion, q57434s from the quest window and q57434e at Kanetsugu (9130092)
talk[q.deepeningSuspicion] = {
	start = begin({
		me("Nobunaga's influence over Maple World's monsters should not be so pervasive."),
		haku("How's Kanetsugu doing, anyway? He's in Orbis, isn't he?"),
	}, me("#b(I'll check on #p9130092# in #m200000000# first.)#k")),
	finish = done(say("Kanna."), {
		say("Aqua Road is in the same condition as El Nath. Nobunaga's influence is spreading across the entire Maple World."),
	}, say("Investigate the other regions while I report back to Momijigaoka.")),
}

-- 57474 Family Seal, q57474s at Haruaki (auto): the end is the Quest.wz act
talk[q.familySeal] = {
	start = begin({
		say("Kanna, you've done so much for the alliance. Let me return the favor."),
		say("Here, the seal of the Tsuchimikado family. Wear its name with pride."),
	}, say("Speak with me again when you're ready.")),
	finish = done(say("Give it a moment."), {
		me("Something feels weird. Is this what it feels like to be famous?"),
	}, say("Ha! Get used to it.")),
}

-- 57435 An Eye on Honnou-ji, q57435s at Haruaki and q57435e at Takeda (9130000)
talk[q.anEyeOnHonnouji] = {
	start = offer({
		me("Master, where is Princess Sakuno?"),
		say("Nobunaga still has the princess. But Shingen has a plan to rescue her."),
	}, say("Ask him if you can help. Will you go?"), say("Then I'll ask someone else."), say("Shingen is the man with the plan, so listen to what he has to say.")),
	finish = done(say("Shingen is the man with the plan, so listen to what he has to say."), {
		me("Shingen-sama, I want to help rescue the princess."),
		say("My plan is to have an elite group infiltrate Honnou-ji and bring her back."),
	}, say("Hey, aren't you elite?")),
}

-- 57436 Honnou-ji Infiltration 1, q57436s at Takeda, ended at Kanetsugu (9130093) behind enterHonnouji
talk[q.honnoujiInfiltration1] = {
	start = offer({
		say("Climb the eastern Honnou-ji wall then sneak in through the eastern temple wing. Kanetsugu will keep you company."),
	}, say("Get to the eastern Honnou-ji walls by heading north from #b#m807020100##k, then rendezvous with Kanetsugu. Ready?"), say("Steel yourself, then."), say("#p9130093# is already at the eastern Honnou-ji walls. Honnou-ji is to the north of #m807020100#.")),
	finish = done(say("Over here, Kanna."), {
		say("Hello, Kanna. My hair warned me of your approach."),
	}, say("This wall is all that separates us from the princess!")),
}

-- 57437 Honnou-ji Infiltration 2 at Kanetsugu (9130093), Quest.wz Say, then q57437e: back to Momijigaoka
talk[q.honnoujiInfiltration2] = {
	start = offer({
		say("Shingen was right. I snooped around the area while you were on your way and the security here is quite lacking."),
		say("We're so close to the eastern temple wing. I almost feel sorry for the enemy. But Master Kenshin's first rule is no mercy, so Oda's Army will see none from us!"),
	}, say("Kanna, I leave the rescue of the princess to you. Climb over the wall to the west."), say("We can't wait long."), say("I shall remain here to protect the escape route. Be cautious. It is still possible that the frail security is a trap.")),
}

function story.honnoujiInfiltration2Finish(npc: Npc, user: User, quest: Quest)
	questTalk.finishLines(npc, user, quest, done(say("I don't see Princess Sakuno by your side."), {
		say("Princess! You're safe!"),
		say("Let's not linger. Back to Momijigaoka, all of us."),
	}), voice)
	if quest.state == kanna.kCompleted then
		user:warp(sengoku.field.momijigaoka)
	end
end

-- 57439 Internal Affairs, q57439s at Haruaki and q57439e at Sakuno (9130021)
talk[q.internalAffairs] = {
	start = offer({
		me("Master, the princess is back in Momijigaoka. The rescue went well."),
		say("Well done, Kanna. Enemy pursuit shouldn't be a problem anymore."),
	}, say("Now go talk to the princess about everything that's happened."), say("Don't keep her waiting."), say("Have you spoken with Princess Sakuno yet?")),
	finish = done(say("Have you spoken with Haruaki?"), {
		say("Kanna, thank you. Without you, I would still be in Nobunaga's hands."),
		me("Now all we have to do is overthrow Nobunaga and return to the original Hinomaru."),
	}, say("Piece of cake, right?")),
}

-- 57458 Maple Adjustment Period, q57458s from the quest window: the 2nd job, the Triple Fan and the medal
local secondJobFan = {
	[kanna.item.tripleFan] = 1,
}

function story.mapleAdjustmentPeriod(npc: Npc, user: User, quest: Quest)
	local secondJobGifts = kanna.withMedal(user, secondJobFan, kanna.medal.cacophonousKanna)
	if user.job ~= kanna.job.kanna1 then
		story.close(npc, me("#b(My spiritual powers have already returned.)#k"))
		return
	end
	if user.level < kanna.kSecondJobLevel then
		story.close(npc, me(`#b(My powers will return once I reach level {kanna.kSecondJobLevel}.)#k`))
		return
	end
	if not user:canExchange(secondJobGifts) then
		story.close(npc, me("#b(I should make room in my Equip inventory for the fan and the medal first.)#k"))
		return
	end
	story.talk(npc, {
		haku("Finally, your real skills are coming back! I'm tired of doing all the work!"),
		me("What exactly do you do, other than sleep?"),
		haku("I do all kinds of stuff... when I have enough Mana, which, might I add, I am still waiting for!"),
		me("That reminds me. I should release some of the Mana I've stored up. The weak magic I've been using won't get me very far."),
	})
	if not kanna.advance(npc, user, quest, kanna.job.kanna2, secondJobGifts) then
		return
	end
	story.close(npc, me("Time to buff up my magic. #b(There's no way this will be enough to overthrow Nobunaga and rescue the princess. I'll have to train to become more powerful.)#k"))
end

-- A Kanna 4200 whose 57458 is done, or who never took the bulb: the 2nd job from an NPC
function story.offerSecondJob(npc: Npc, user: User): boolean
	if user.job ~= kanna.job.kanna1 or user.level < kanna.kSecondJobLevel then
		return false
	end
	local quest = user:quest(kanna.quest.mapleAdjustmentPeriod)
	if quest.state == kanna.kNotStarted and not quest:canStart() then
		return false
	end
	story.mapleAdjustmentPeriod(npc:speaker(kanna.npc.haku), user, quest)
	return true
end

-- The Ninja Spy Journal (2430824): the scouts' notes on Oda's vassals
function story.readNinjaSpyJournal(npc: Npc)
	story.talk(npc, {
		say("#e[Ninja Spy Journal]#n\r\nThe journal of Oda's army of ninja. They spied on the major leaders of the land and recorded their findings here."),
		say("...#bUesugi Kenshin#k: seen near the second road of the maple hills. Do not engage. She fights like a demon."),
		say("...#bTsuchimikado Haruaki#k: whereabouts unknown. Our master wishes the Onmyouji found before the next ritual."),
	})
	story.close(npc, say("...The rest of the pages are smeared with mud. There might be more clues about Oda's vassals out there."))
end

-- The Honnou-ji rescue, q57141d in 807050201-807050204: one scene per field, then QR 57437
local function rescueRunning(user: User): boolean
	local quest = user:quest(kanna.quest.honnoujiInfiltration2)
	return quest.state == kanna.kStarted and quest.record ~= kanna.sakunoRescued
end

local function rescueScene(user: User, lines: { Line })
	direction.begin(user, { lock = false })
	direction.talk(user, lines)
	direction.finish(user)
end

function story.honnoujiScene(user: User, field: Field)
	if not rescueRunning(user) then
		return
	end
	kanna.enterSolo(user, field.id, kanna.event.honnouji)
	local sakuno = sengoku.npc.sakunoHonnouji
	if field.id == sengoku.field.honnoujiEasternWallExterior then
		rescueScene(user, {
			me("The eastern temple wing is just ahead."),
			haku("I can smell her. The princess is close. And so are the guards, so keep it down."),
		})
		user:progressMessage("Sneak into the temple and find Princess Sakuno.")
	elseif field.id == sengoku.field.honnoujiTemple then
		rescueScene(user, {
			by(sakuno, "Who's there? Kanna? Is that really you?"),
			me("Princess! I'm here to take you home. Can you walk?"),
			by(sakuno, "I can. Nobunaga's men left me alone after the light. They seemed as lost as we are."),
			haku("Less talking, more running!"),
		})
		user:warp(sengoku.field.honnoujiEasternGrounds)
	elseif field.id == sengoku.field.honnoujiEasternGrounds then
		rescueScene(user, {
			by(sakuno, "Kanna, the courtyard... It's so quiet."),
			me("Kanetsugu is holding the escape route. Stay close to me, Princess."),
		})
		user:warp(sengoku.field.honnoujiEasternWallEscape)
	elseif field.id == sengoku.field.honnoujiEasternWallEscape then
		rescueScene(user, {
			by(kanna.npc.kanetsuguHonnouji, "Princess Sakuno! Thank the heavens. Kanna, you did it."),
			by(sakuno, "Thank you both. I'm fine, truly."),
		})
		user:quest(kanna.quest.honnoujiInfiltration2):setRecord(kanna.sakunoRescued)
		user:progressMessage("Report to Kanetsugu.")
	end
end

-- The NPC steps by template id: started quests first, then the first one that can start
local steps: { [number]: { kanna.Step } } = {
	[kanna.npc.kanetsuguHillside] = {
		{ quest = kanna.quest.unfamiliarHillside, finish = finish },
		{ quest = kanna.quest.zipangusWorld, offer = start, finish = finish },
		{ quest = kanna.quest.freshStart, reminder = "The base is to the east. Follow me." },
	},
	[kanna.npc.kanetsuguEntrance] = {
		{ quest = kanna.quest.freshStart, finish = story.freshStartFinish },
	},
	[sengoku.npc.mouri] = {
		{ quest = kanna.quest.powerless, offer = story.powerlessStart, finish = finish },
		{ quest = kanna.quest.adaptation1, offer = start, finish = finish },
		{ quest = kanna.quest.adaptation2, offer = start, finish = finish },
		{ quest = kanna.quest.adaptation3, offer = start, finish = finish },
		{ quest = kanna.quest.blindAndBattered1, offer = start, finish = finish },
		{ quest = kanna.quest.blindAndBattered2, offer = start, finish = finish },
		{ quest = kanna.quest.threeNinjas, offer = story.threeNinjasOffer, again = true },
		{ quest = kanna.quest.echigosDragon, finish = finish },
		{ quest = kanna.quest.commandingAura, offer = start },
		{ quest = kanna.quest.foxTailMystery, offer = start, reminder = "Isn't that Tsuchimikado?" },
	},
	[kanna.npc.kenshinRoad] = {
		{ quest = kanna.quest.blindAndBattered3, finish = story.blindAndBattered3Finish },
		{ quest = kanna.quest.blindAndBattered4, offer = start, finish = finish },
	},
	[sengoku.npc.kenshin] = {
		{ quest = kanna.quest.echigosDragon, offer = start, reminder = "Motonari requests your presence." },
	},
	[sengoku.npc.haruaki] = {
		{ quest = kanna.quest.foxTailMystery, finish = finish },
		{ quest = kanna.quest.pickingUpThePieces, offer = start, finish = finish },
		{ quest = kanna.quest.nativeHelp, offer = start, reminder = "Start by going down the hill to the east. There's a town with inhabitants to the south of #b#m807020100##k." },
		{ quest = kanna.quest.familySeal, offer = start, finish = finish },
		{ quest = kanna.quest.anEyeOnHonnouji, offer = start, reminder = "Shingen is the man with the plan, so listen to what he has to say." },
		{ quest = kanna.quest.internalAffairs, offer = start, reminder = "Have you spoken with Princess Sakuno yet?" },
	},
	[sengoku.npc.takeda] = {
		{ quest = kanna.quest.anEyeOnHonnouji, finish = finish },
		{ quest = kanna.quest.honnoujiInfiltration1, offer = start, reminder = "#p9130093# is already at the eastern Honnou-ji walls, north of #m807020100#." },
	},
	[sengoku.npc.sakuno] = {
		{ quest = kanna.quest.internalAffairs, finish = finish },
	},
	[kanna.npc.kinoKonoko] = {
		{ quest = kanna.quest.nativeHelp, finish = finish },
		{ quest = kanna.quest.firstContact, offer = start, finish = finish },
	},
	[kanna.npc.neinheart] = {
		{ quest = kanna.quest.toEreve, finish = finish },
		{ quest = kanna.quest.audienceWithTheEmpress, offer = start, reminder = "The Empress is with Shinsoo over to the right. Please mind your manners." },
		{ quest = kanna.quest.scalingTheElNathMountains, offer = start, reminder = "You should hurry to Orbis." },
	},
	[kanna.npc.cygnus] = {
		{ quest = kanna.quest.audienceWithTheEmpress, finish = finish },
	},
	[kanna.npc.kanetsuguOrbis] = {
		{ quest = kanna.quest.scalingTheElNathMountains, finish = finish },
		{ quest = kanna.quest.toEachHisOwn, offer = start, reminder = "Alcaster is in El Nath." },
		{ quest = kanna.quest.deepeningSuspicion, finish = finish },
	},
	[kanna.npc.alcaster] = {
		{ quest = kanna.quest.toEachHisOwn, finish = finish },
		{ quest = kanna.quest.factOrFiction, offer = start, finish = finish },
	},
	[kanna.npc.kanetsuguHonnouji] = {
		{ quest = kanna.quest.honnoujiInfiltration1, finish = finish },
		{ quest = kanna.quest.honnoujiInfiltration2, offer = start, finish = story.honnoujiInfiltration2Finish },
	},
}

-- An NPC of the line clicked by a Kanna: true once a step ran
function story.serve(npc: Npc, user: User): boolean
	if not kanna.isKanna(user) then
		return false
	end
	local npcSteps = steps[npc.id]
	if npcSteps == nil then
		return false
	end
	return kanna.serve(npc, user, npcSteps)
end

return story
