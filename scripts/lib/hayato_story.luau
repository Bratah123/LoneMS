--!strict
-- The Hayato story from the prologue to the 2nd job: scenes, quest talks and the NPC steps of 57102-57162
local direction = require("lib/direction")
local hayato = require("lib/hayato")
local hayatoAdvancement = require("lib/hayato_advancement")
local kanna = require("lib/kanna")
local sengoku = require("lib/sengoku")

local story = {}

type Line = direction.Line

local function me(text: string): Line
	return { text = text, player = true }
end

local function by(speaker: number, text: string): Line
	return { text = text, speaker = speaker }
end

local function say(text: string): Line
	return { text = text }
end

local function speakerOf(npc: Npc, line: Line): Npc
	local speaker = line.speaker
	if speaker ~= nil then
		return npc:speaker(speaker)
	end
	return npc
end

-- Every line as Next; an ask or a closing line follows
function story.talk(npc: Npc, lines: { Line })
	for _, line in lines do
		speakerOf(npc, line):sayNext(line.text, { playerSpeaks = line.player })
	end
end

-- The last line has OK
function story.close(npc: Npc, line: Line)
	speakerOf(npc, line):sayOk(line.text, { playerSpeaks = line.player })
end

-- Next on every line, OK on the last
local function speak(npc: Npc, lines: { Line })
	for index, line in lines do
		if index < #lines then
			speakerOf(npc, line):sayNext(line.text, { playerSpeaks = line.player })
		else
			story.close(npc, line)
		end
	end
end

local notNow = me("#b(I can't do this right now.)#k")
local makeRoom = me("#b(I should make room in my inventory first.)#k")

type Offer = {
	lines: { Line },
	-- An accept after the lines; none starts the quest on the last line
	question: Line?,
	decline: Line?,
	-- Said once the quest started, OK on the last
	after: { Line }?,
	-- Said when the start act fails
	failed: Line?,
}

local function offer(npc: Npc, quest: Quest, spec: Offer): boolean
	story.talk(npc, spec.lines)
	local question = spec.question
	if question ~= nil and not speakerOf(npc, question):askAccept(question.text, { playerSpeaks = question.player }) then
		story.close(npc, spec.decline or notNow)
		return false
	end
	if not quest:start() then
		story.close(npc, spec.failed or notNow)
		return false
	end
	local after = spec.after
	if after ~= nil and #after > 0 then
		speak(npc, after)
	end
	return true
end

type Finish = {
	-- Said while the end demand still fails
	notYet: Line,
	lines: { Line },
	-- An accept before the completion
	question: Line?,
	decline: Line?,
	closing: { Line }?,
	-- Items the script gives or takes after the act, checked first
	gifts: { [number]: number }?,
	-- Items the act gives, checked first so a full tab gets the reason
	room: { [number]: number }?,
	-- EXP the rewardSummary lists that no act gives
	exp: number?,
}

local function finish(npc: Npc, user: User, quest: Quest, spec: Finish): boolean
	if not quest:canComplete() then
		story.close(npc, spec.notYet)
		return false
	end
	local gifts = spec.gifts
	local room = spec.room
	if (gifts ~= nil and not user:canExchange(gifts)) or (room ~= nil and not user:canExchange(room)) then
		story.close(npc, makeRoom)
		return false
	end
	story.talk(npc, spec.lines)
	local question = spec.question
	if question ~= nil and not speakerOf(npc, question):askYesNo(question.text, { playerSpeaks = question.player }) then
		story.close(npc, spec.decline or notNow)
		return false
	end
	if not quest:complete() then
		story.close(npc, makeRoom)
		return false
	end
	if gifts ~= nil then
		user:exchange(gifts)
	end
	local exp = spec.exp
	if exp ~= nil then
		user:gainExp(exp, true)
	end
	local closing = spec.closing
	if closing ~= nil and #closing > 0 then
		speak(npc, closing)
	end
	return true
end

-- A bulb quest offered at the NPC that ends it: the start talk, then the end talk at once
local function startThenFinish(npc: Npc, user: User, quest: Quest, start: Offer, done: Finish)
	if offer(npc, quest, start) then
		finish(npc, user, quest, done)
	end
end

local function walk(user: User, input: string, ms: number)
	user:forcedInput(input)
	user:delay(ms)
	user:forcedInput("none")
end

-- The player vanishes while a JPKenji text plays
local function showText(user: User, text: string)
	user:setVanish(true)
	user:delay(hayato.textLeadMs)
	user:screenEffect(text)
	user:delay(hayato.textMs)
	user:setVanish(false)
end

local function playBalloons(user: User, here: Field, balloons: { hayato.Balloon })
	for _, balloon in balloons do
		local path = `{hayato.balloonPath}{balloon.index}`
		local npcId = balloon.npc
		local objectId = if npcId ~= nil then here:findNpc(npcId) else 0
		if objectId > 0 then
			direction.npcBalloon(user, objectId, path, balloon.ms)
		else
			direction.balloon(user, path, balloon.ms)
		end
		user:delay(balloon.ms)
	end
end

-- How long each forced walk holds before the next talk
local easternWallWalkMs = 3000
local courtyardWalkMs = 1700
local courtyardDashMs = 800
local templePlazaWalkMs = 1000
local stepMs = 1000
local spawnSettleMs = 100
local beatMs = 500

-- 807100000: Takeda sends Hayato over the wall
local function easternWallScene(user: User, here: Field)
	local scene = hayato.prologue.easternWall
	direction.begin(user, { lock = false })
	local takeda = here:findNpc(hayato.npc.tutorialTakeda)
	here:npcShow(takeda, false)
	showText(user, scene.text)
	here:npcShow(takeda, true)
	walk(user, "left", easternWallWalkMs)
	direction.talk(user, scene.lines)
	direction.finish(user)
	user:progressMessage(scene.message)
end

-- 807100011: over the wall, then the Eastern Grounds
local function easternWallClimbScene(user: User)
	direction.begin(user)
	showText(user, hayato.prologue.easternWallClimb.text)
	direction.finish(user)
	user:warp(hayato.field.easternGrounds)
end

-- 807100001: the soldiers at the gate, once per copy
local function easternGroundsScene(user: User, here: Field)
	local scene = hayato.prologue.easternGrounds
	if here:mobCount() == 0 then
		for _, x in hayato.gateSoldierXs do
			here:spawnMobs(hayato.mob.odaSoldier, x, hayato.gateSoldierY)
			here:spawnMobs(hayato.mob.akechiSoldier, x, hayato.gateSoldierY)
		end
	end
	direction.begin(user, { lock = false })
	playBalloons(user, here, scene.balloons)
	direction.talk(user, scene.lines)
	direction.finish(user)
	user:screenEffect(hayato.attackGuide)
end

-- 807100003: Akechi Mitsuhide, then Takeda's charge
local function courtyardScene(user: User, here: Field)
	local scene = hayato.prologue.courtyard
	direction.begin(user, { lock = false })
	local akechi = here:findNpc(hayato.npc.akechi)
	here:npcShow(akechi, false)
	showText(user, scene.text)
	here:npcShow(akechi, true)
	walk(user, "left", courtyardWalkMs)
	direction.talk(user, scene.meeting)
	local takeda = here:spawnNpc(hayato.npc.tutorialTakeda, scene.takedaX, scene.takedaY)
	user:delay(spawnSettleMs)
	direction.talk(user, scene.takedaArrives)
	user:delay(beatMs)
	playBalloons(user, here, scene.firstBalloons)
	direction.talk(user, scene.standoff)
	user:delay(beatMs)
	playBalloons(user, here, scene.clash)
	walk(user, "left", courtyardDashMs)
	user:setVanish(true)
	playBalloons(user, here, scene.parting)
	here:npcAction(takeda, "attack")
	direction.npcBalloon(user, takeda, hayato.shingenAttack, hayato.shingenAttackMs, 0, 0)
	user:delay(hayato.shingenAttackMs)
	here:removeNpc(takeda)
	user:setVanish(false)
	direction.finish(user)
	user:warp(hayato.field.templePlaza)
end

-- A prologue field enter (kenjiTutoDirection): a new Hayato goes into its copy, then the field's scene
function story.prologueScene(user: User, here: Field)
	if user.job ~= hayato.job.hayatoJr then
		return
	end
	local id = here.id
	local fields = hayato.field
	if id ~= fields.easternWall and id ~= fields.easternWallClimb and id ~= fields.easternGrounds and id ~= fields.courtyard then
		return
	end
	hayato.ensureMarker(user)
	hayato.enterSolo(user, id, hayato.event.prologue)
	if id == fields.easternWall then
		easternWallScene(user, here)
	elseif id == fields.easternWallClimb then
		easternWallClimbScene(user)
	elseif id == fields.easternGrounds then
		easternGroundsScene(user, here)
	else
		courtyardScene(user, here)
	end
end

-- The Honnou-ji Eastern Door (9131009, kenjiTutoGate): opens once no soldier is left in the user's copy
function story.easternGate(npc: Npc, user: User)
	if user.field:mobCount() > 0 then
		npc:sayOk(hayato.prologue.gate.blocked)
		return
	end
	user:warp(hayato.field.easternGroundsGate)
end

-- Takeda Shingen (9131007, kenjiTutoShingen): his talk past the gate, else the order
function story.tutorialTakeda(npc: Npc, user: User)
	local scene = hayato.prologue.easternGroundsGate
	if user.fieldId ~= hayato.field.easternGroundsGate then
		npc:sayOk(scene.elsewhere)
		return
	end
	speak(npc, scene.lines)
end

-- Honnou-ji Temple Plaza (807100004) event00 (kenjiTutoDirection): Princess No, then the light
function story.templePlaza(user: User, portal: Portal)
	if user.job ~= hayato.job.hayatoJr then
		return
	end
	local scene = hayato.prologue.templePlaza
	local here = portal.field
	direction.begin(user, { lock = false })
	user:forcedInput("none")
	direction.talk(user, scene.lines)
	here:npcAction(here:findNpc(hayato.npc.princessNo), "step")
	user:delay(stepMs)
	playBalloons(user, here, scene.balloons)
	walk(user, "left", templePlazaWalkMs)
	direction.finish(user)
	user:warp(sengoku.field.unfamiliarHillside)
end

-- hayatoJobChange, Unfamiliar Hillside (807040000): a new Hayato wakes up as a level 10 Hayato (4100)
function story.jobChange(user: User, _field: Field): boolean
	if not hayato.isHayato(user) then
		return false
	end
	hayato.ensureMarker(user)
	if user.job ~= hayato.job.hayatoJr then
		return true
	end
	direction.begin(user)
	user:playVideo("JPHayato.avi")
	kanna.growTo(user, hayato.kFirstJobLevel)
	if not user:setJob(hayato.job.hayato1) then
		log(`[Hayato] character {user.id} could not become job {hayato.job.hayato1}`)
	end
	user:resetAp("str")
	direction.finish(user)
	return true
end

-- 57102 Stranger in a Strange Land, Quest.wz Say: the bulb, or Yukimori (9130031)
local strangerStart: Offer = {
	lines = {
		me("Where am I? Where is the princess? Where is the Mist Cutter?!"),
		me("Shattered... Nobunaga destroyed everything I had."),
		me("This is no time for moping. I must remember my training. There was the battle, and a flash of light..."),
	},
	after = { me("And now this unfamiliar place. I do not see the walls of Honnou-ji, the fires of battle. I swear there was a voice. I'd better look around.") },
}

local strangerFinish: Finish = {
	notYet = say("Rest a little longer."),
	lines = {
		say("Are you all right? You were out for a minute there. You look surprised."),
	},
	closing = { say("Your injuries seemed light. Give yourself a moment to become acclimated, and you will be fine.") },
}

function story.strangerOffer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, strangerStart, strangerFinish)
end

function story.strangerFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, strangerFinish)
end

-- 57103 Picking up the Pieces, q57103s and q57103e at Yukimori (9130031)
function story.pickingUpThePiecesStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {},
		question = say("I am Yamanaka Yukimori, a retainer to the Amago clan. I was at Honnou-ji with you. Before we continue, may I ask your name?"),
		decline = say("Take your time. You took quite a blow."),
		after = {
			me("My name is Anegasaki Kenji, heir to the Matsuyama clan, and the child of Anegasaki Tomonobu."),
			say("Anegasaki Kenji... I've heard that name before! It's my honor to meet the master of Battoujutsu."),
			me("Please do not fawn over me, noble warrior. If I had known you were at Honnou-ji, I would have greeted you as a brother."),
			say("Much has happened since the raid on Honnou-ji. I will fill you in when you have gathered yourself."),
		},
	})
end

function story.pickingUpThePiecesFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Gather yourself first. Then we will talk."),
		lines = {
			say("This place appears to be our land, but do you feel it? The air is too sweet, the ground too soft."),
			me("But it looks like Japan, like our home."),
			say("I too believed this place to be Japan, but I assure you it is not. We are in a different world. Whatever that strange light was at Honnou-ji, it has sent us somewhere we could never have imagined."),
			me("This sounds preposterous, yet..."),
		},
		question = say("I will take you to the others. We have established a temporary base of operations, hidden in the forest at the top of this hill. You will see that I speak the truth."),
		decline = say("Speak to me again when you wish to enter our base of operations."),
	})
end

-- 57104 The New Base, Quest.wz Say, from Yukimori (9130031) to Yukimori (9130024): the act's gear and medal
function story.theNewBaseOffer(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {},
		question = say("We have christened our base Momijigaoka. It is hidden by a copse of scarlet maple trees. I will take you there."),
		decline = say("Do you need more time to recover? I won't rush you."),
		after = { say("Follow the path up the hill to the east. I will meet you at the entrance.") },
	})
end

-- Quest.wz 57104 act 1: one of each equip and 100 of each potion
local newBaseItems = {
	[hayato.item.simpleIronSword] = 1,
	[hayato.item.musashiHelm] = 1,
	[hayato.item.musashiArmor] = 1,
	[hayato.item.musashiShoes] = 1,
	[hayato.item.musashiGloves] = 1,
	[hayato.item.whiteTigerBlade] = 1,
	[hayato.medal.bushido] = 1,
	[hayato.item.redPotion] = 100,
	[hayato.item.bluePotion] = 100,
}

function story.theNewBaseFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Momijigaoka is at the top of that hill."),
		lines = {
			say("This is Momijigaoka. Many great leaders preside within its walls. Ask around, and you will find the path to your destiny."),
			say("I will take my leave. I'm glad I found another survivor in this strange land. I wish you well."),
		},
		room = newBaseItems,
		closing = { say("Oh, if you have lost your weapon, take one of mine. I know they are not of noble standing, but they will serve you well.") },
	})
end

-- 57105 Powerless, q57105s and q57105e at Mouri (9130008)
function story.powerlessStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Who are you?"),
			me("Mouri Motonari! We met at the Honnou-ji military council. I am Anegasaki Kenji, a retainer to the Matsuyama clan. I've just arrived."),
			say("The Mouri welcome you to Momijigaoka, Matsuyama clan. My sons and I were the first to arrive, so we set up a base of operations. We must all work together, under my guidance, to adjust to this new world."),
			me("What do you mean 'adjust'?"),
		},
		question = say("Attempt to move as you normally would, Anegasaki Kenji."),
		decline = say("Then stand there like a scarecrow. I have no time for idle visitors."),
	})
end

function story.powerlessFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Well? Move!"),
		lines = {
			me("Argh! I-I cannot control my muscles. I feel as though I were covered in rice paste. Are my injuries that severe?"),
			say("The rules of this world are quite different from Japan. The shift in spiritual energies has weakened even the strongest among us."),
			me("What good is all my training if I cannot move without hindrance? What curse has befallen us?"),
		},
		question = say("I have no need for soldiers without the simple willpower to overcome a small obstacle. There is a solution to every problem."),
		decline = say("Then wallow. Come back when you want a solution."),
	})
end

-- 57106-57108 Adaptation 1-3 at Mouri, Quest.wz Say: the dojos behind the in00 portal
local function adaptationOffer(text: string, accepted: string): (Npc, User, Quest) -> ()
	return function(npc: Npc, _user: User, quest: Quest)
		offer(npc, quest, {
			lines = { say(text) },
			question = say(accepted),
			decline = say("Come back when you're ready to train."),
			after = { say("The Training Dojo is through the portal at the left of the town.") },
		})
	end
end

local function adaptationFinish(notYet: string, lines: { string }): (Npc, User, Quest) -> ()
	return function(npc: Npc, user: User, quest: Quest)
		local talk: { Line } = { say("You returned. That's a start.") }
		for index = 1, #lines - 1 do
			table.insert(talk, say(lines[index]))
		end
		finish(npc, user, quest, { notYet = say(notYet), lines = talk, closing = { say(lines[#lines]) } })
	end
end

story.adaptation1Offer = adaptationOffer(
	"You will find our temporary training grounds lacking, but worthy enough for your purposes.",
	"Perhaps you can prove your usefulness by defeating #r10 of my #o9421508#s#k in #bTraining Dojo 1#k."
)
story.adaptation1Finish = adaptationFinish("I thought I had made myself clear. Ten #o9421508# familiars in the Training Dojo. Go.", {
	"You need more training if you're to be of any substantial help towards my cause.",
})
story.adaptation2Offer = adaptationOffer(
	"I don't care how tired you are right now. Move on to the next lesson.",
	"Go to the next Training Dojo and battle the stronger familiars, #r#o9421509#s#k. And do try to look presentable while you do it."
)
story.adaptation2Finish = adaptationFinish("I would like you to destroy... 20 of the #o9421509#s. Bring me their heads if you'd like.", {
	"I'd heard you were a master of Battoujutsu, but you haven't shown me anything to be impressed with. You should continue your training.",
})
story.adaptation3Offer = adaptationOffer(
	"I was hoping you would have higher standards for yourself. Weren't you named the Bladed Falcon? Such a moniker is undeserved, from what I have seen. Nonetheless, let us continue.",
	"Take down #r30 of the #o9421510#s#k stationed in #bTraining Dojo 3#k. They will be much stronger. Perhaps you can join them, if you prove yourself!"
)
story.adaptation3Finish = adaptationFinish("Are the #o9421510#s in Training Dojo 3 too strong for you? I should not be surprised...", {
	"I suppose you're proud of yourself, having turned my training dummies into horse feed. You will understand that I don't have the resources to continue your journey of self-improvement.",
	"Take time to prepare for the battles ahead. The enemies will be fighting back this time.",
})

-- 57109 Dark Times, the bulb with no script: Mouri passes it for a player who missed the bulb
local darkTimesStart: Offer = {
	lines = {
		me("The daimyo was good enough to provide me a training ground, despite their feeble resources, but my powers still elude me. The realities of this new world are maddening. Will I ever find my strength?"),
	},
	after = { me("I must collect my thoughts. And perhaps find a good daikon-infused hot pot.") },
}

-- Quest.wz 57109 act 1: 100 of each potion
local darkTimesItems = {
	[hayato.item.orangePotion] = 100,
	[hayato.item.bluePotion] = 100,
}

local darkTimesFinish: Finish = {
	notYet = me("#b(Not yet...)#k"),
	lines = {
		me("My first mission must be to regain my power. Only then will I be of use to the alliance."),
		me("Only then will I be able to save the princess. I cannot imagine the fear and strain she must be experiencing, but I will revisit it upon Nobunaga tenfold."),
		me("Before any of that, I must locate the scoundrel Oda Nobunaga. The people of this strange land can not possibly be prepared for the evil he will bring."),
	},
	room = darkTimesItems,
	closing = { me("The road ahead is long and winding, fraught with peril, as it must be. I will free Momijigaoka of its troubles, then I will deal with the demon king.") },
}

function story.darkTimesOffer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, darkTimesStart, darkTimesFinish)
end

function story.darkTimesFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, darkTimesFinish)
end

-- 57110 Counterintelligence, q57110s at Mouri: the seal case comes from the Oda Scouts, the bulb ends it
function story.counterintelligenceStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("A report has just come in about soldiers in dark armor circling the outskirts of Momijigaoka."),
			me("Soldiers in dark armor... Oda! They must have been brought to this world as well!"),
			say("There is no doubt they are Oda's soldiers. However, I am sure they have not discovered the base. Their movements are too erratic."),
		},
		question = say("It is only a matter of time before they stumble onto our nest, most likely due to blind luck. We would be best served if someone were to go fight them. Don't you think, Hayato?"),
		decline = say("Then I will wait for someone with more spine."),
		after = { say("Well then, I suppose you should get to work. The reports mention #b#m807010000##k. Defeat #r30 #o9421511#s#k and bring me any #b#t4033306##k they carry.") },
	})
end

function story.counterintelligenceFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Oh honorable samurai, will you dispatch a troop of Oda Scouts? I know there is a small force to the east. Certainly your trusty blade will not falter."),
		lines = {
			say("I am fairly confident in Momijigaoka's secrecy. Oda's troops seem to stumble about with no orders, and a fog cannot be dispelled by a fan."),
		},
		closing = { say("However, I am troubled by the presence of this four diamond crest. It must mean...") },
	})
end

-- 57111 The Search for Takeda Shingen 1: the bulb, or Mouri; q57111e at Mouri
local searchForTakeda1Start: Offer = {
	lines = {
		me("The crest is that of Takeda Shingen, but I cannot comprehend why. Takeda's men are prideful and strong. They would not surrender to the Oda clan. They must be in danger!"),
	},
	after = { me("Takeda's soldiers will be nearby. I will get to the bottom of this mystery.") },
}

local searchForTakeda1Finish: Finish = {
	notYet = say("Have you found any sign of the Takeda?"),
	lines = {
		me("Motonari, the crest on those cases belongs to the Takeda clan. Their men must be close."),
		say("You are sharper than you look. A young Takeda warrior, Sanada Yukimura, stumbled into Momijigaoka while you were away."),
		say("He was at Takeda Shingen's side, but they were separated in battle. He has not stopped pacing since."),
	},
}

function story.searchForTakeda1Offer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, searchForTakeda1Start, searchForTakeda1Finish)
end

function story.searchForTakeda1Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, searchForTakeda1Finish)
end

-- 57112 The Search for Takeda Shingen 2, q57112s at Mouri and q57112e at Takeda (9130055)
function story.searchForTakeda2Start(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Yukimura believes his master may be trapped on #b#m807010100##k. Oda's scouts are thickest there."),
		},
		question = say("The Tiger of Kai is a valuable ally, loud as he may be. Will you find him?"),
		decline = say("A samurai who abandons an ally is no samurai at all."),
		after = { say("#b#m807010100##k is past #m807010000#, east of Momijigaoka. Go.") },
	})
end

function story.searchForTakeda2Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Takeda-Daimyo may be stuck on Maple Hill Road 2. Please help him."),
		lines = {
			say("Who goes there? Show yourself, or taste the fury of the Takeda!"),
			me("Takeda-Daimyo! It's me, Anegasaki Kenji. Yukimura sent me to find you."),
			say("Hayato! Hahaha! I knew that boy would send someone. I've been fighting these Oda dogs all day and night."),
		},
		closing = { say("I hate to admit it, falcon, but even my glorious mane is drooping. I could use a hand.") },
	})
end

-- 57113 Cutting a Swath, q57113s and q57113e at Takeda (9130055)
function story.cuttingASwathStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("These Oda scouts just keep coming. I'm not tired, you understand. My legs are just... resting while standing."),
		},
		question = say("Cut a path through #r30 #o9421512#s#k so we can get back to Momijigaoka. Can you do that?"),
		decline = say("Then I'll just stand here and look majestic until you change your mind."),
		after = { say("That's the spirit! Clear them out, and I'll be right behind you.") },
	})
end

function story.cuttingASwathFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("There are still too many of them. Keep cutting, falcon!"),
		lines = {
			say("Look at them run! You fight like a whole cavalry, Hayato."),
			me("Let us return to Momijigaoka, Takeda-Daimyo. Yukimura has worried himself sick."),
		},
		closing = { say("Hahaha! That boy worries about everything. Lead the way. I'll see you at the base.") },
	})
end

-- 57114 The Tiger Daimyou, q57114s at Takeda (9130000) and q57114e at Mouri: the potions of its rewardSummary
function story.tigerDaimyouStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Back safe and sound in Momijigaoka, and my hair is as glorious as ever. And look, Kenshin and Kanetsugu made it back too!"),
		},
		question = say("Go tell Motonari everything that has happened. He'll want to hear it from you, not from me shouting across the camp."),
		decline = say("Suit yourself. I'll shout it across the camp, then."),
		after = { say("Motonari is in the middle of town. You can't miss his scowl.") },
	})
end

-- Quest.wz 57114 rewardSummary, with no act
local tigerDaimyouGifts = {
	[hayato.item.whitePotion] = 100,
	[hayato.item.manaElixir] = 100,
}

function story.tigerDaimyouFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Speak with Shingen first."),
		lines = {
			say("Shingen and Kenshin, both in Momijigaoka. The alliance is regaining its former strength."),
		},
		gifts = tigerDaimyouGifts,
		closing = { say("All we need now is a skilled leader. A role I am, of course, willing to bear. Take these, you will need them.") },
	})
end

-- 57115 Samurai Skirmish 1 at Mouri, Quest.wz Say, autoComplete
function story.samuraiSkirmish1Offer(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("The falcon returns. You have no doubt realized that Oda knows where we are. His men are practically swarming the eastern reaches of our base."),
			say("It is only a matter of time before he descends upon Momijigaoka, and we will not last the day if that happens."),
		},
		question = say("We must act first. To wait for luck is to wait for death. Will you grace us with your sword?"),
		decline = say("We cannot wait for the enemy to establish a base. This mission is critical to our success."),
		after = { say("I knew you would be willing to acquiesce. Go to #b#m807020000##k, and take care of the enemy forces there.") },
	})
end

function story.samuraiSkirmish1Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Hurry to Momijigahara 1 and take care of the Oda Soldiers. I would like fifty, but feel free to dispatch more if you are able."),
		lines = { say("How goes the attack? Do not tarry.") },
		closing = { say("The enemy will only grow stronger. We cannot afford for any one man to under-perform.") },
	})
end

-- 57118 Samurai Skirmish 2 at Mouri: auto started, q57118e
function story.samuraiSkirmish2Offer(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {},
		question = say("My plan was a success. If I am not the next Shogun, it will only be because I am too effective. You continue your assault. I will tell you when we are done thinning their ranks."),
		decline = say("A samurai who rests on one victory loses the war."),
		after = { say("Go to #b#m807020100##k and hunt down #r50 #o9421514#s#k.") },
	})
end

function story.samuraiSkirmish2Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("You must break their command structure, sellsword! Go to Momijigahara 2 and hunt down 50 Oda Warriors."),
		lines = {
			say("You have them in disarray. They will not be able to attack Momijigaoka for a while in their current state."),
			me("One of their warriors was carrying this. A white fox tail."),
		},
		closing = { say("A fox tail? How curious. Bring it to me when you have a moment. I may know something of it.") },
	})
end

-- 57119 Fox Tail Mystery, q57119s at Mouri and q57119e at Haruaki (9130010)
function story.foxTailMysteryStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			me("Motonari, why would the Oda Warriors carry white fox tails?"),
			say("A Cloud Foxtail. Other warriors found them during the battle as well. Gather them in one place, and see what they hide."),
		},
		question = say("Isn't that the specialty of a certain Onmyouji? Will you look into it?"),
		decline = say("Suit yourself."),
		after = { say("Is... is that #b#p9130010##k?") },
	})
end

function story.foxTailMysteryFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("The foxtails called me here, it seems."),
		lines = {
			me("Tsuchimikado Haruaki! The foxtails... they summoned you?"),
			say("So it would seem, young samurai. As you gathered them, I felt a tug, and here I am. Though I have no idea why."),
		},
		closing = { say("Hmm. A mystery for another day. Have you eaten?") },
	})
end

-- 57120 Picking up the Pieces, q57120s and q57120e at Haruaki: the potions of its rewardSummary
function story.pickingUpThePieces2Start(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			me("Haruaki, what happened at Honnou-ji that day?"),
			say("I'll tell you all I know. The alliance's next steps are becoming clear."),
		},
		question = say("Listen well. Then I have something to tell you privately."),
		decline = say("When you're ready, then."),
		after = { say("Speak with me again once you have taken it all in.") },
	})
end

-- Quest.wz 57120 rewardSummary: the potions its act does not give
local pickingUpThePiecesGifts = {
	[hayato.item.whitePotion] = 100,
	[hayato.item.manaElixir] = 100,
}

function story.pickingUpThePieces2Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Have you been listening?"),
		lines = {
			say("Oda is preparing to go after the princess again. If he enacts the ritual a second time, there is no telling where we will end up."),
		},
		gifts = pickingUpThePiecesGifts,
		closing = { say("You need to regain your strength and prepare to fight him again. Take these. A samurai cannot fight on an empty stomach.") },
	})
end

-- 57121 Finding New Strength at Haruaki, Quest.wz Say, ended at Kino Konoko (9110002)
function story.findingNewStrengthOffer(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Hayato, you seem to have adjusted to your new surroundings, though you look more spindly than usual. Do not neglect your training. Nobunaga will not be a pushover."),
			say("Challenging the Oda clan head-on with our army would be suicide. Nobunaga has shown an impressive knowledge of this world in his short time here. It would be like facing a day of sport with improper diet."),
		},
		question = say("So, I have something to ask of you. Leave us. Go, and take in this new world. Find allies, find power. Find out what they eat to stay trim... everything is pigs and fat here. Only then will you truly be of any use in the coming battle."),
		decline = say("Are you almost ready? No one here has juiced in days. I think I feel my skin flaking off!"),
		after = {
			say("Yes! You'll find a town with inhabitants to the south of #b#m807020100##k. The enemy has most likely created a pathway to get to it."),
			say("Let me know when you're prepared to depart. And do not tell the others. They will not understand."),
		},
	})
end

function story.findingNewStrengthFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Welcome to the Mushroom Shrine."),
		lines = {},
		closing = { say("Welcome to the Mushroom Shrine. How can I help you? Oh! Please don't step on that spot. I just swept it.") },
	})
end

-- 57122 First Contact, q57122s and q57122e at Kino Konoko
function story.firstContactStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			me("I am Anegasaki Kenji of the Matsuyama clan. My allies and I came from another world, and we seek allies against Oda Nobunaga."),
			say("Oh my. All these new armies have the residents of the Mushroom Shrine so worried."),
		},
		question = say("Will you hear what I know about this world?"),
		decline = say("Come back anytime. Just mind the floor."),
		after = { say("Then listen closely.") },
	})
end

function story.firstContactFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Where was I?"),
		lines = {
			say("I'm just a shamaness who works at the shrine. But this world is called Maple World, and many heroes protect it."),
			say("If you want to learn the lay of the land, go see #b#p1012100##k in #bHenesys#k on Victoria Island. Spinel here at the shrine can take you there."),
		},
		closing = { say("Tell her I sent you. She doesn't bite. Usually.") },
	})
end

-- 57123 Victoria or Bust: the bulb, or Athena Pierce (1012100), who ends it
local victoriaStart: Offer = {
	lines = {
		me("I must pay a visit to this Victoria Island, to learn the lay of the land. Afterwards, I can investigate Ereve, Edelstein, and Ossyria. Perhaps one of them will have a decent millet stew."),
	},
	after = { me("The shrine maiden suggested Athena Pierce in Henesys. I am a foreigner here. I will go, and do what I must to reach Victoria Island.") },
}

local victoriaFinish: Finish = {
	notYet = say("Hey you! I need to talk to you."),
	lines = {
		say("Hey you! I need to talk to you."),
		me("I am Anegasaki Kenji. Kino Konoko of the Mushroom Shrine sent me."),
		say("Strange armor, strange swords and a story about another world... You're one of the warriors the monsters have been whispering about."),
	},
	closing = { say("Inter-dimensional teleportation, huh? I'm skeptical, but I'll hear you out.") },
}

function story.victoriaOrBustOffer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, victoriaStart, victoriaFinish)
end

function story.victoriaOrBustFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, victoriaFinish)
end

-- 57128 Grendel the Possibly Useful, q57128s at Athena (auto, act 0 gives the letter) and q57128e at Grendel (1032001)
function story.grendelStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("If what you say is true, you'll need someone who knows more about magic than I do."),
		},
		question = say("Take this #b#t4033308##k to #b#p1032001##k in Ellinia. He'll be the old guy. Will you go?"),
		decline = say("Then I can't help you."),
		failed = makeRoom,
		after = { say("Talk to Grendel the Really Old in the Ellinia Magic Library. You can take the Regular Taxi to get there quickly.") },
	})
end

-- q57128e takes the letter the start act gave
local athenasLetterTaken = {
	[hayato.item.athenasLetter] = -1,
}

function story.grendelFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Who might you be?"),
		lines = {
			say("Who might you be? Ah, a letter from Athena. Let me see..."),
			say("Another world, a burst of light, and warriors scattered across Maple World. Fascinating. Truly fascinating."),
		},
		gifts = athenasLetterTaken,
		closing = { say("I will study this. In the meantime, keep your eyes open. Strange things are stirring on Victoria Island.") },
	})
end

-- 57129 Touch of Chaos, q57129s from the bulb (or Athena) and q57129e at Francis (9130067)
function story.touchOfChaosStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			me("#b(A carrier pigeon... with a letter from Athena Pierce.)#k"),
			say("Someone in armor like yours met with the Black Wings, an evil organization, in the little building near the #bGolem's Temple Entrance#k."),
		},
		question = me("#b(Could Nobunaga be making his move? I should get to the small room east of the Golem's Temple Entrance right away.)#k"),
		decline = me("#b(I need to prepare first.)#k"),
	})
end

function story.touchOfChaosFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Some guy... or girl... Some person in armor like yours met with the Black Wings in the little building near the Golem's Temple Entrance."),
		lines = {
			say("Hmph. Mitsuhide's little errand boy, sneaking around my cave? How rude."),
			me("So it is true. Akechi Mitsuhide is in league with the Black Wings. What is Oda scheming?"),
		},
		closing = { say("Scheming? Me? I just pull the strings. Run along before I find some for you.") },
	})
end

-- 57130 The Call of Athena: the bulb, or Athena; q57130e at Athena
local callOfAthenaStart: Offer = {
	lines = {
		me("Akechi Mitsuhide wants help from the Black Wings? Nobunaga's ambitions have grown. He must seek to control both Japan and this new land."),
	},
	after = { me("Nobunaga must be curbed like the rabid dog he is. I must return to the blue-eyed archer and tell her of the danger she is in.") },
}

local callOfAthenaFinish: Finish = {
	notYet = say("Did you find the building near the Golem's Temple Entrance?"),
	lines = {
		me("Your letter was right. Akechi Mitsuhide, one of Oda's generals, is in contact with the Black Wings."),
		say("The Oda clan and the Black Wings together... Maple World will be in grave danger."),
	},
	closing = { say("I'll gather reinforcements from all around Maple World. You've done well, Hayato.") },
}

function story.callOfAthenaOffer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, callOfAthenaStart, callOfAthenaFinish)
end

function story.callOfAthenaFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, callOfAthenaFinish)
end

-- 57131 The Vast Unknown, q57131s at Athena (auto) and q57131e at Yukimori (9130079) in Orbis
function story.vastUnknownStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Hayato, my scouts spotted some troops in armor like yours near #b#m200000000##k."),
		},
		question = say("It could be the Oda clan, or it could be your friends. Will you go and see?"),
		decline = say("I'll keep watch, then."),
		after = { say("Orbis floats high above the clouds. Take the ship from Ellinia Station.") },
	})
end

function story.vastUnknownFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Hayato? Is that you?"),
		lines = {
			say("Hayato? Is that you? I never thought I'd see a familiar face up in these clouds."),
			me("Yukimori! What are you doing in Orbis?"),
		},
		closing = { say("Kanetsugu and I followed rumors of strange soldiers. It seems we are not the only ones who landed far from home.") },
	})
end

-- 57132 A Fortunate Meeting, q57132s at Yukimori (9130079), ended at Spiruna (2032001), Quest.wz Say
function story.fortunateMeetingStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("The people here speak of a fortune-teller named #b#p2032001##k who lives in Cloud Park IV. If anyone has seen the Oda clan, she has."),
		},
		question = say("Will you pay her a visit?"),
		decline = say("Then I will keep searching the city."),
		after = { say("Her house is past Cloud Park, at the edge of Orbis.") },
	})
end

function story.fortunateMeetingFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Who are you?"),
		lines = {
			say("Who are you?"),
			me("I am Anegasaki Kenji. I seek news of soldiers in armor like mine."),
		},
		closing = { say("Armor like yours... Yes, I have seen such men. They do not come in peace.") },
	})
end

-- 57133 The Touch of Oda 1, q57133s and q57133e at Spiruna: the hideout behind her in00
function story.touchOfOda1Start(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Strangers in your kind of armor have been lurking in the hidden passage behind my house. They brought dark magic with them."),
		},
		question = say("Will you drive them out? Defeat #r5 #o9421565#s#k and the #r#o9421566##k with them."),
		decline = say("Then I will keep my door locked."),
		after = { say("The passage is through the door at the right of my house.") },
	})
end

function story.touchOfOda1Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("The Oda soldiers are still in the passage behind my house."),
		lines = {
			say("They're gone? Thank you. The passage feels lighter already."),
			me("Nobunaga's touch has reached Orbis. And a ninja of the Black Wings fought beside them."),
		},
		closing = { say("This seems very similar to what happened on Victoria Island. You should tell your friends.") },
	})
end

-- 57137 The Full Report: the bulb (start act warps to Orbis ph02_1), or Yukimori; q57137e at Yukimori (9130079)
local fullReportStart: Offer = {
	lines = {
		me("Just as Athena Pierce feared, Nobunaga has allied himself with the nefarious Black Wings..."),
		me("What could he be scheming that he would require their power? Perhaps his forces are weaker than I thought."),
	},
	after = { me("I should check on Yukimori. A familiar face might do him well.") },
}

local fullReportFinish: Finish = {
	notYet = say("Hayato. Did you find anything?"),
	lines = {
		me("The Oda clan and the Black Wings are working together, here in Orbis too."),
		say("Then it is worse than I thought. I heard of similar troubles in Ludibrium."),
	},
	closing = { say("I will report back to Momijigaoka. You should investigate further, then return home.") },
}

function story.fullReportOffer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, fullReportStart, fullReportFinish)
end

function story.fullReportFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, fullReportFinish)
end

-- 57138 Return Orders, q57138s from the bulb (or Haruaki), ended at Haruaki, Quest.wz Say
local returnOrdersStart: Offer = {
	lines = {
		me("#b(A letter from Haruaki. He has discovered the princess's whereabouts!)#k"),
	},
	after = { me("#b(I must get back to Momijigaoka on the double and talk to Haruaki.)#k") },
}

local returnOrdersFinish: Finish = {
	notYet = say("Hello, young samurai."),
	lines = {
		say("Hello, young samurai. Have you eaten? Are you prepared for the news?"),
	},
	closing = { say("The princess is alive. And we know where Nobunaga is keeping her.") },
}

function story.returnOrdersStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, returnOrdersStart)
end

function story.returnOrdersOffer(npc: Npc, user: User, quest: Quest)
	startThenFinish(npc, user, quest, returnOrdersStart, returnOrdersFinish)
end

function story.returnOrdersFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, returnOrdersFinish)
end

-- 57139 An Eye on Honnou-ji, q57139s at Haruaki and q57139e at Takeda (9130000): its rewardSummary EXP
function story.anEyeOnHonnoujiStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			me("Haruaki, where is the princess?"),
			say("Nobunaga still has the princess. But Shingen has a plan to rescue her."),
		},
		question = say("Ask him if you can help. Will you go?"),
		decline = say("Then I'll ask someone else."),
		after = { say("Shingen is the man with the plan, so listen to what he has to say.") },
	})
end

-- Quest.wz 57139 rewardSummary: 8,848 EXP, with no act
local anEyeOnHonnoujiExp = 8848

function story.anEyeOnHonnoujiFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Shingen is the man with the plan, so listen to what he has to say."),
		lines = {
			me("Takeda-Daimyo, I want to help rescue the princess."),
			say("My plan is to have an elite group infiltrate Honnou-ji and bring her back."),
		},
		exp = anEyeOnHonnoujiExp,
		closing = { say("Hey, aren't you elite?") },
	})
end

-- 57140 Honnou-ji Infiltration 1, q57140s at Takeda, ended at Yukimura (9130080) behind enterHonnouji
function story.honnoujiInfiltration1Start(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("Climb the eastern Honnou-ji wall, then sneak into the Eastern Wing. Yukimura will watch your back."),
		},
		question = say("Head north from #b#m807020100##k to meet up with Yukimura. Ready?"),
		decline = say("Steel yourself, then."),
		after = { say("#b#p9130080##k is preparing a battalion east of the Honnou-ji walls. Knowing him, you will need to be there to supervise.") },
	})
end

function story.honnoujiInfiltration1Finish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Over here, Hayato."),
		lines = {
			say("Hayato! Master Shingen said you would come. The battalion is ready."),
		},
		closing = { say("This wall is all that separates us from the princess!") },
	})
end

-- 57141 Honnou-ji Infiltration 2 at Yukimura (9130080), Quest.wz Say, then q57141e: back to Momijigaoka
function story.honnoujiInfiltration2Offer(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			say("The Mouri dogs were right. Security in this area is lax as can be."),
		},
		question = say("The Eastern wing of the temple is right over this wall. Prove yourself worthy of your name, Bladed Falcon. The princess needs you."),
		decline = say("We can't wait long."),
		after = { say("I shall remain here to protect the escape route. Be cautious. It is still possible that the frail security is a trap.") },
	})
end

function story.honnoujiInfiltration2Finish(npc: Npc, user: User, quest: Quest)
	if finish(npc, user, quest, {
		notYet = say("I don't see Princess Sakuno by your side."),
		lines = {
			say("Princess! You're safe!"),
			say("Let's not linger. Back to Momijigaoka, all of us."),
		},
	}) then
		user:warp(sengoku.field.momijigaoka)
	end
end

-- 57143 Internal Affairs, q57143s at Haruaki and q57143e at Sakuno (9130021)
function story.internalAffairsStart(npc: Npc, _user: User, quest: Quest)
	offer(npc, quest, {
		lines = {
			me("Haruaki, the princess is back in Momijigaoka. The rescue went well."),
			say("Well done, Hayato. Enemy pursuit shouldn't be a problem anymore."),
		},
		question = say("Princess Sakuno has had time to regain her bearings. Go find out what she knows."),
		decline = say("Don't keep her waiting."),
		after = { say("Have you spoken with Princess Sakuno yet?") },
	})
end

function story.internalAffairsFinish(npc: Npc, user: User, quest: Quest)
	finish(npc, user, quest, {
		notYet = say("Have you spoken with Haruaki?"),
		lines = {
			say("Hayato, thank you. Without you, I would still be in Nobunaga's hands."),
			me("With the princess safe, all that's left is Nobunaga. Once he's gone, we can return to Japan, and I can restore my clan's rightful place."),
		},
		closing = { say("The Matsuyama clan could ask for no finer heir.") },
	})
end

-- 57162 Maple Adjustment Period, q57162s from the bulb: the 2nd job and The Bladed Falcon's Medal
function story.mapleAdjustmentPeriod(npc: Npc, user: User, quest: Quest)
	if user.job ~= hayato.job.hayato1 then
		story.close(npc, me("#b(My Battoujutsu has already returned.)#k"))
		return
	end
	if user.level < hayato.kSecondJobLevel then
		story.close(npc, me(`#b(My strength will return once I reach level {hayato.kSecondJobLevel}.)#k`))
		return
	end
	local gifts = kanna.withMedal(user, {}, hayato.medal.bladedFalcon)
	if not user:canExchange(gifts) then
		story.close(npc, me("#b(I should make room in my Equip inventory for the medal first.)#k"))
		return
	end
	story.talk(npc, {
		me("This battle is not over, yet I feel a sense of peace. This world is not so different from my own."),
		me("I feel like my old self, yet stronger. I believe this world holds many new challenges for me."),
	})
	if quest.state == hayato.kNotStarted and not quest:forceStart() then
		story.close(npc, notNow)
		return
	end
	if quest.state ~= hayato.kCompleted and not quest:forceComplete() then
		story.close(npc, notNow)
		return
	end
	if not user:setJob(hayato.job.hayato2) then
		log(`[Hayato] character {user.id} could not become job {hayato.job.hayato2}`)
		return
	end
	user:exchange(gifts)
	story.close(npc, me("I have not yet regained all of my Battoujutsu skills, but one day they will return. One day, the falcon will take flight once again."))
end

-- A Hayato 4100 at level 30 who never took the bulb: the 2nd job from Haruaki
function story.offerSecondJob(npc: Npc, user: User): boolean
	if user.job ~= hayato.job.hayato1 or user.level < hayato.kSecondJobLevel then
		return false
	end
	local quest = user:quest(hayato.quest.mapleAdjustmentPeriod)
	if quest.state == hayato.kNotStarted and not quest:canStart() then
		return false
	end
	if not npc:askYesNo("Your Battoujutsu is returning, I can see it in your stance. Shall we find out how much?") then
		npc:sayOk("Whenever you are ready, young samurai.")
		return true
	end
	story.mapleAdjustmentPeriod(npc, user, quest)
	return true
end

-- The Honnou-ji rescue, q57141d in 807050201-807050204: one scene per field, then QR 57141
local function rescueRunning(user: User): boolean
	local quest = user:quest(hayato.quest.honnoujiInfiltration2)
	return quest.state == hayato.kStarted and quest.record ~= hayato.sakunoRescued
end

local function sceneTalk(user: User, lines: { Line })
	direction.begin(user, { lock = false })
	direction.talk(user, lines)
	direction.finish(user)
end

-- q57141d, 807050201-807050204
function story.honnoujiScene(user: User, here: Field): boolean
	if not hayato.isHayato(user) then
		return false
	end
	if not rescueRunning(user) then
		return true
	end
	hayato.enterSolo(user, here.id, hayato.event.honnouji)
	local sakuno = sengoku.npc.sakunoHonnouji
	local yukimura = hayato.npc.yukimura
	if here.id == sengoku.field.honnoujiEasternWallExterior then
		sceneTalk(user, {
			me("The Eastern Wing is just ahead. Princess Sakuno must be inside."),
			me("#b(The guards are few. I must move quickly and quietly.)#k"),
		})
		user:progressMessage("Sneak into the temple and find Princess Sakuno.")
	elseif here.id == sengoku.field.honnoujiTemple then
		sceneTalk(user, {
			by(sakuno, "Who's there? Hayato? Is that really you?"),
			me("Princess! I'm here to take you home. Can you walk?"),
			by(sakuno, "I can. Nobunaga's men left me alone after the light. They seemed as lost as we are."),
			me("Then let us not waste their confusion. Stay close."),
		})
		user:warp(sengoku.field.honnoujiEasternGrounds)
	elseif here.id == sengoku.field.honnoujiEasternGrounds then
		sceneTalk(user, {
			by(sakuno, "Hayato, the courtyard... It's so quiet."),
			me("Yukimura is holding the escape route. Stay close to me, Princess."),
		})
		user:warp(sengoku.field.honnoujiEasternWallEscape)
	elseif here.id == sengoku.field.honnoujiEasternWallEscape then
		sceneTalk(user, {
			by(yukimura, "Princess Sakuno! Thank the heavens. Hayato, you did it."),
			by(sakuno, "Thank you both. I'm fine, truly."),
		})
		user:quest(hayato.quest.honnoujiInfiltration2):setRecord(hayato.sakunoRescued)
		user:progressMessage("Report to Sanada Yukimura.")
	end
	return true
end

-- q57141p, 807050200 west00 and 807050204 out00: the climb over the wall
function story.honnoujiPortal(user: User, portal: Portal): boolean
	if not hayato.isHayato(user) then
		return false
	end
	if portal.field.id == sengoku.field.honnoujiEasternWallEscape then
		user:warp(sengoku.field.honnoujiEasternWall)
	end
	local quest = user:quest(hayato.quest.honnoujiInfiltration2)
	if user.instanceId == hayato.kSharedInstance then
		user:message("The wall is too high to climb here.")
	elseif quest.state ~= hayato.kStarted then
		user:message("Talk to Sanada Yukimura before you climb the wall.")
	elseif quest.record == hayato.sakunoRescued then
		user:message("The princess is safe. Report to Sanada Yukimura.")
	else
		user:warp(sengoku.field.honnoujiEasternWallExterior)
	end
	return true
end

-- enterHonnouji, 807020100 north00: the late story's entries first, then the rescue copy for 57140 / 57141
function story.enterHonnouji(user: User, portal: Portal): boolean
	if not hayato.isHayato(user) then
		return false
	end
	if hayatoAdvancement.enterHonnoujiPortal(user, portal) then
		return true
	end
	if hayato.isCompleted(user, hayato.quest.honnoujiInfiltration2) then
		return false
	end
	if user:questState(hayato.quest.honnoujiInfiltration1) == hayato.kNotStarted then
		user:message("Honnou-ji is heavily guarded. You can't get in without a plan.")
		return true
	end
	user:createInstance(hayato.event.honnouji, sengoku.field.honnoujiEasternWall)
	return true
end

-- momijiTraining, 807000000 in00: the Training Dojo copy of the started Adaptation quest
local dojos = {
	{ quest = hayato.quest.adaptation1, field = sengoku.field.trainingDojo1 },
	{ quest = hayato.quest.adaptation2, field = sengoku.field.trainingDojo2 },
	{ quest = hayato.quest.adaptation3, field = sengoku.field.trainingDojo3 },
}

function story.trainingDojo(user: User, _portal: Portal): boolean
	if not hayato.isHayato(user) then
		return false
	end
	for _, dojo in dojos do
		if hayato.isStarted(user, dojo.quest) then
			user:createInstance(hayato.event.dojo, dojo.field)
		end
	end
	return false
end

-- q57104portal, 807040000 / 807040100 east00: the shared warps up the hill serve a Hayato as they are
function story.hillsidePortal(_user: User, _portal: Portal): boolean
	return false
end

-- momiji_Enter, 807000000: the marker repair
function story.momijigaokaEnter(user: User, _field: Field): boolean
	if not hayato.isHayato(user) then
		return false
	end
	hayato.ensureMarker(user)
	return true
end

-- The Victoria detour of 57129: scr00 of the Golem's Temple Entrance, while the quest runs
function story.golemTempleDoor(user: User): boolean
	if not hayato.isHayato(user) or not hayato.isStarted(user, hayato.quest.touchOfChaos) then
		return false
	end
	user:warp(hayato.field.abandonedHideout, hayato.hideoutEntrance)
	return true
end

-- enterDMpt, Hidden Path (910600101) in00: the Puppeteer's Hidden Cave for 57129
function story.hiddenPathDoor(user: User)
	if not hayato.isHayato(user) or not hayato.isStarted(user, hayato.quest.touchOfChaos) then
		user:message("The rock wall is cold and silent.")
		return
	end
	user:warp(hayato.field.puppeteersCave)
end

-- hayatoDM, Puppeteer's Hidden Cave (807050000): Akechi meets the Black Wings, then Francis's room
function story.puppeteersCave(user: User)
	if not hayato.isHayato(user) or not hayato.isStarted(user, hayato.quest.touchOfChaos) then
		return
	end
	local akechi = hayato.npc.akechi
	local francis = hayato.npc.francis
	sceneTalk(user, {
		by(akechi, "The Black Wings will have their ritual stones, and Lord Nobunaga will have his gateway. A fair trade, wouldn't you say?"),
		by(francis, "Fair? Hmph. My master doesn't do fair. But he does like a useful puppet."),
		by(akechi, "Careful, little puppeteer. Strings can be cut from both ends."),
		me("#b(Akechi Mitsuhide... and an agent of the Black Wings. I must not let him slip away.)#k"),
	})
	user:warp(hayato.field.puppeteersCaveInner)
end

-- q57133p, Spiruna's house (200050001) in00 and the hideout (807050100) out00: 57133's copy
function story.odaHideoutDoor(user: User, portal: Portal)
	if portal.field.id == hayato.field.odaHideout then
		user:warp(hayato.field.spirunasHouse, hayato.spirunaDoor)
	end
	if not hayato.isHayato(user) or not hayato.isStarted(user, hayato.quest.touchOfOda1) then
		user:message("The door is locked tight.")
		return
	end
	user:createInstance(hayato.event.odaTouch, hayato.field.odaHideout)
end

-- On the floor at y 83, from x -540 to 540; the user enters at x -365
local onmyoujiXs = { -100, 50, 200, 350, 450 }
local ninjaX = 500
local hideoutSpawnY = 80

-- q57133m, the hideout (807050100): the Oda Onmyouji and the Black Wings Ninja, once per copy
function story.odaHideout(user: User, here: Field)
	if not hayato.isHayato(user) or not hayato.isStarted(user, hayato.quest.touchOfOda1) then
		return
	end
	hayato.enterSolo(user, here.id, hayato.event.odaTouch)
	if here:mobCount() > 0 then
		return
	end
	for _, x in onmyoujiXs do
		here:spawnMobs(hayato.mob.odaOnmyouji, x, hideoutSpawnY)
	end
	here:spawnMobs(hayato.mob.blackWingsNinja, ninjaX, hideoutSpawnY)
	user:progressMessage("Defeat the Oda Onmyouji and the Black Wings Ninja.")
end

-- The NPC steps by template id: started quests first, then the first one that can start
local q = hayato.quest
local steps: { [number]: { kanna.Step } } = {
	[hayato.npc.yukimoriHillside] = {
		{ quest = q.strangerInAStrangeLand, offer = story.strangerOffer, finish = story.strangerFinish },
		{ quest = q.pickingUpThePieces, offer = story.pickingUpThePiecesStart, finish = story.pickingUpThePiecesFinish },
		{ quest = q.theNewBase, offer = story.theNewBaseOffer, reminder = "Momijigaoka is at the top of that hill." },
	},
	[hayato.npc.yukimoriEntrance] = {
		{ quest = q.theNewBase, finish = story.theNewBaseFinish },
	},
	[sengoku.npc.mouri] = {
		{ quest = q.powerless, offer = story.powerlessStart, finish = story.powerlessFinish },
		{ quest = q.adaptation1, offer = story.adaptation1Offer, finish = story.adaptation1Finish },
		{ quest = q.adaptation2, offer = story.adaptation2Offer, finish = story.adaptation2Finish },
		{ quest = q.adaptation3, offer = story.adaptation3Offer, finish = story.adaptation3Finish },
		{ quest = q.darkTimes, offer = story.darkTimesOffer, finish = story.darkTimesFinish },
		{ quest = q.counterintelligence, offer = story.counterintelligenceStart, finish = story.counterintelligenceFinish },
		{ quest = q.searchForTakeda1, offer = story.searchForTakeda1Offer, finish = story.searchForTakeda1Finish },
		{ quest = q.searchForTakeda2, offer = story.searchForTakeda2Start, reminder = "Takeda-Daimyo may be stuck on Maple Hill Road 2. Please help him." },
		{ quest = q.tigerDaimyou, finish = story.tigerDaimyouFinish },
		{ quest = q.samuraiSkirmish1, offer = story.samuraiSkirmish1Offer, finish = story.samuraiSkirmish1Finish },
		{ quest = q.samuraiSkirmish2, offer = story.samuraiSkirmish2Offer, finish = story.samuraiSkirmish2Finish },
		{ quest = q.foxTailMystery, offer = story.foxTailMysteryStart, reminder = "Is... is that #b#p9130010##k?" },
	},
	[hayato.npc.takedaRoad] = {
		{ quest = q.searchForTakeda2, finish = story.searchForTakeda2Finish },
		{ quest = q.cuttingASwath, offer = story.cuttingASwathStart, finish = story.cuttingASwathFinish },
	},
	[sengoku.npc.takeda] = {
		{ quest = q.tigerDaimyou, offer = story.tigerDaimyouStart, reminder = "Go tell Motonari everything that has happened." },
		{ quest = q.anEyeOnHonnouji, finish = story.anEyeOnHonnoujiFinish },
		{ quest = q.honnoujiInfiltration1, offer = story.honnoujiInfiltration1Start, reminder = "#b#p9130080##k is preparing a battalion east of the Honnou-ji walls, north of #m807020100#." },
	},
	[sengoku.npc.haruaki] = {
		{ quest = q.foxTailMystery, finish = story.foxTailMysteryFinish },
		{ quest = q.pickingUpThePieces2, offer = story.pickingUpThePieces2Start, finish = story.pickingUpThePieces2Finish },
		{ quest = q.findingNewStrength, offer = story.findingNewStrengthOffer, reminder = "Go down the hill to the east. There's a town south of Momijigahara. It will be relatively easy to find with Oda's men tromping all about." },
		{ quest = q.returnOrders, offer = story.returnOrdersOffer, finish = story.returnOrdersFinish },
		{ quest = q.anEyeOnHonnouji, offer = story.anEyeOnHonnoujiStart, reminder = "Shingen is the man with the plan, so listen to what he has to say." },
		{ quest = q.internalAffairs, offer = story.internalAffairsStart, reminder = "Have you spoken with Princess Sakuno yet?" },
	},
	[sengoku.npc.sakuno] = {
		{ quest = q.internalAffairs, finish = story.internalAffairsFinish },
	},
	[hayato.npc.kinoKonoko] = {
		{ quest = q.findingNewStrength, finish = story.findingNewStrengthFinish },
		{ quest = q.firstContact, offer = story.firstContactStart, finish = story.firstContactFinish },
	},
	[hayato.npc.athena] = {
		{ quest = q.victoriaOrBust, offer = story.victoriaOrBustOffer, finish = story.victoriaOrBustFinish },
		{ quest = q.grendel, offer = story.grendelStart, reminder = "Talk to Grendel the Really Old in the Ellinia Magic Library. You can take the Regular Taxi to get there quickly." },
		{ quest = q.touchOfChaos, offer = story.touchOfChaosStart, reminder = "Someone in armor like yours met with the Black Wings in the little building near the Golem's Temple Entrance. I can't believe they're using our temple for their stupid evil!" },
		{ quest = q.callOfAthena, offer = story.callOfAthenaOffer, finish = story.callOfAthenaFinish },
		{ quest = q.vastUnknown, offer = story.vastUnknownStart, reminder = "Orbis floats high above the clouds. Take the ship from Ellinia Station." },
	},
	[hayato.npc.grendel] = {
		{ quest = q.grendel, finish = story.grendelFinish },
	},
	[hayato.npc.francis] = {
		{ quest = q.touchOfChaos, finish = story.touchOfChaosFinish },
	},
	[hayato.npc.yukimoriOrbis] = {
		{ quest = q.vastUnknown, finish = story.vastUnknownFinish },
		{ quest = q.fortunateMeeting, offer = story.fortunateMeetingStart, reminder = "Spiruna's house is past Cloud Park, at the edge of Orbis." },
		{ quest = q.fullReport, offer = story.fullReportOffer, finish = story.fullReportFinish },
	},
	[hayato.npc.spiruna] = {
		{ quest = q.fortunateMeeting, finish = story.fortunateMeetingFinish },
		{ quest = q.touchOfOda1, offer = story.touchOfOda1Start, finish = story.touchOfOda1Finish },
	},
	[hayato.npc.yukimura] = {
		{ quest = q.honnoujiInfiltration1, finish = story.honnoujiInfiltration1Finish },
		{ quest = q.honnoujiInfiltration2, offer = story.honnoujiInfiltration2Offer, finish = story.honnoujiInfiltration2Finish },
	},
}

-- Said when no step of this line or the late story runs, in place of a Kanna's line
local idle: { [number]: string } = {
	[sengoku.npc.haruaki] = "Hayato! Have you been eating properly? You can't defeat Nobunaga on an empty stomach.",
}

-- An NPC of the line clicked by a Hayato: this line's steps, then the late story's. True once one ran
function story.npcTalk(npc: Npc, user: User): boolean
	if not hayato.isHayato(user) then
		return false
	end
	local npcSteps = steps[npc.id]
	if npcSteps ~= nil and kanna.serve(npc, user, npcSteps) then
		return true
	end
	if npc.id == sengoku.npc.haruaki and story.offerSecondJob(npc, user) then
		return true
	end
	if hayatoAdvancement.npcTalk(npc, user) then
		return true
	end
	local line = idle[npc.id]
	if line ~= nil then
		npc:sayOk(line)
		return true
	end
	return false
end

return story
