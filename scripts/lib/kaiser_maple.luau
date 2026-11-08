--!strict
-- The Kaiser's Maple World chain 25768-25787: its ids and the NPC talks of each step
local kaiser = require("lib/kaiser")

local maple = {}

maple.quest = {
	evilInSleepywood = 25768,
	drakeAttack1 = 25769,
	darkSource = 25770,
	wildKargo = 25771,
	tauromacis = 25772,
	taurospear = 25773,
	straightToTheSource = 25774,
	analyzingTheEvil = 25775,
	orbisCloudPiece = 25776,
	approachOfTheAlliance = 25779,
	justLikeMagnus = 25780,
	newAlliance = 25781,
	desertScarf = 25783,
	blackMageLaboratory = 25785,
	transcendents = 25786,
	toFenelle = 25787,
	-- Ilji's Drake line for every class: 2582 opens after 2581 or 25769, 25770 needs 2585
	explorerDrakeAttack1 = 2581,
	drakeAttack2 = 2582,
	drakeAttack3 = 2583,
	drakeAttack4 = 2584,
	drakeAttack5 = 2585,
	memoryKeeper = 3507,
}

maple.npc = {
	ilji = 1061019,
	gwin = 1061013,
	neinheart = 1101002,
	shinsoo = 1101001,
	memoryKeeper = 2140001,
	beldar = kaiser.npc.beldar,
	kylan = kaiser.npc.kylan,
	fenelle = kaiser.npc.fenelle,
}

maple.item = {
	evilEssence = 4033353,
	evilEssenceSample = 4033377,
	pixieCloudPiece = 4033354,
	desertScarf = 4033380,
}

maple.skill = {
	-- Skill.wz 6000.img: the Kaiser's Link Skill that the 6609 mailbox notice names
	ironWill = 60000222,
}

export type Line = string | { me: string }

type Offer = {
	quest: number,
	lines: { Line },
	question: string,
	accepted: Line?,
	decline: string,
}

type Finish = {
	quest: number,
	lines: { Line },
	closing: Line,
	notYet: string,
}

type Route = {
	npc: number,
	finish: { Finish },
	offer: { Offer },
}

local kNotNow = "Let's talk about this later."

function maple.talk(npc: Npc, lines: { Line })
	for index, line in lines do
		if type(line) == "string" then
			if index == 1 then
				npc:sayNext(line)
			else
				npc:sayNextPrev(line)
			end
		elseif index == 1 then
			npc:sayNext(line.me, { playerSpeaks = true })
		else
			npc:sayNextPrev(line.me, { playerSpeaks = true })
		end
	end
end

local function sayLast(npc: Npc, line: Line)
	if type(line) == "string" then
		npc:sayOk(line)
	else
		npc:sayOk(line.me, { playerSpeaks = true })
	end
end

local function offer(npc: Npc, quest: Quest, step: Offer)
	maple.talk(npc, step.lines)
	if not npc:askAccept(step.question) then
		npc:sayOk(step.decline)
		return
	end
	if not quest:start() then
		npc:sayOk(kNotNow)
		return
	end
	local accepted = step.accepted
	if accepted ~= nil then
		sayLast(npc, accepted)
	end
end

local function finish(npc: Npc, quest: Quest, step: Finish)
	if not quest:canComplete() then
		npc:sayOk(step.notYet)
		return
	end
	maple.talk(npc, step.lines)
	if not quest:complete() then
		npc:sayOk(kNotNow)
		return
	end
	sayLast(npc, step.closing)
end

-- A started step of this NPC first, then the first one the user can start
local function route(npc: Npc, user: User, steps: Route): boolean
	if npc.id ~= steps.npc then
		return false
	end
	for _, step in steps.finish do
		local quest = user:quest(step.quest)
		if quest.state == kaiser.kStarted then
			finish(npc, quest, step)
			return true
		end
	end
	for _, step in steps.offer do
		local quest = user:quest(step.quest)
		if quest.state == kaiser.kNotStarted and quest:canStart() then
			offer(npc, quest, step)
			return true
		end
	end
	return false
end

local drakeAttack1: Offer = {
	quest = maple.quest.drakeAttack1,
	lines = {},
	question = "You ARE going to help me, right? Right?",
	accepted = "Good! I came to #m105000000# to get stronger, but...well, the #b#o5130100##k creatures are so scary that I can't train. Don't give me that look. Big teeth! Sharp claws! Huge eyes! Ugh, I'm scaring myself.\r\nHunt #r#o4130100# x30#k and let me know what their weakness is.",
	decline = "Err... Yes?",
}

local ilji: Route = {
	npc = maple.npc.ilji,
	finish = {
		{
			quest = maple.quest.evilInSleepywood,
			lines = {
				"Hey there, stranger! Can ya give me a hand with something?",
				{ me = "#bHold up. I'm sensing some pretty nasty evil around here. Where would it be coming from?#k" },
				"Evil? We got plenty of that at the Cursed Temple. I mean...it's cursed. Come on.",
				{ me = "#bHuh...it feels like the Specters, but different. Ah well. What did you need help with?#k" },
			},
			closing = "Oh, that. I'm training right now, but things have gone a little wrong. You might be able to help me get back on track.",
			notYet = "Hm? I'm training right now.",
		},
		{
			quest = maple.quest.drakeAttack1,
			lines = {
				"Thirty already? That is quite a haul!\r\nSo the #o4130100# attacks with a simple charge? All I have to do is watch carefully and keep it at bay.",
			},
			closing = "Great! This is a huge help.\r\nHey, um, could I ask you another favor?",
			notYet = "Did you find the #r#o4130100##k's weakness? You can find them at the #b#m105010000##k right outside of #m105000000#.",
		},
		{
			quest = maple.quest.explorerDrakeAttack1,
			lines = {
				"Thirty already? That is quite a haul!\r\nSo the #o4130100# attacks with a simple charge? All I have to do is watch carefully and keep it at bay.",
			},
			closing = "Thank you! I think this will help a lot!",
			notYet = "Did you find the #r#o4130100##k's weakness? You can find them at the #b#m105010000##k right outside of #m105000000#.",
		},
		{
			quest = maple.quest.drakeAttack2,
			lines = {
				"You sure are a speedy monster hunter!\r\nSo, the #b#o5130100##k may be stronger than the #o4130100#, but it has the same attack pattern. You just gotta take them out quick!",
			},
			closing = "Thank you! I think this will really help a lot!",
			notYet = "Did you get to check out the #r#o5130100##k monsters yet? #b#m105020000##k, just a bit beyond #m105000000#, is their habitat.",
		},
		{
			quest = maple.quest.drakeAttack3,
			lines = {
				"How did you get so fast?\r\nSo, the #b#o6130100##k has a very dangerous fire attack. That means I have to keep a lot of recovery items around and hope for the best!",
			},
			closing = "Thank you, #b#h0##k!\r\nI'll be well prepared!",
			notYet = "You want to know where the #r#o6130100##k lurks? Look around #b#m105020100##k. Please defeat #r40#k of them and tell me what they're weak against.",
		},
		{
			quest = maple.quest.drakeAttack4,
			lines = {},
			closing = "#b#h0##k, I must learn all of your secrets!\r\nI see now. The #o6230600# has a long attack range, so I should be even more careful than before and keep an eye on my back!",
			notYet = "The #r#o6230600##k comes out deep in the #b#m105020300##k. That place is very frosty and scary.",
		},
		{
			quest = maple.quest.drakeAttack5,
			lines = {
				"Another great victory!\r\nI see, I have to combine all of your techniques into one to match with that monster!",
			},
			closing = "I'll never forget all you've done for me. I'll be a powerful warrior when you return!",
			notYet = "The #r#o6230601##k live in the #b#m105020400##k, far below the ground. I will wait until you return with 50 of them defeated.",
		},
	},
	offer = {
		drakeAttack1,
		{
			quest = maple.quest.explorerDrakeAttack1,
			lines = {
				"Hello #b#h0##k!\r\nMy name is #b#p1061019##k.\r\nI have a favor to ask of you.",
				"I came to #m105000000#, to get stronger. B-but the #b#o5130100##k are so scary that I can't train.",
				"Those big teeth...! Scary claws! When those huge eyes look at me, I freeze up and my legs start to shake. I just can't move.",
			},
			question = "I heard that you head out to the Swamp a lot, #b#h0##k.\r\nCould I trouble you to teach me how to defeat the #b#o5130100##k monsters, please?",
			accepted = "Thank you! Oh, thank you so much!\r\nFirst catch #r30 #o4130100# monsters#k, and see if you can tell me their weaknesses.",
			decline = "Oh... You can't? I'm sorry for asking such a big favor... *sniff*",
		},
		{
			quest = maple.quest.drakeAttack2,
			lines = {
				"#b#h0##k!\r\nThank you so much for before.\r\nThanks to you, I think I can take on the #o4130100# without losing my courage! I probably can't fight one, but I bet I can at least look at it.",
			},
			question = "Can you teach me #bhow to beat #o5130100# monsters#k? They're stronger than the #o4130100# monsters. If I can beat up the tough one, I can certainly beat up the other.",
			accepted = "Thank you! Thank you so much!\r\nJust like last time, please catch #r30 #o5130100# monsters#k and tell me what their weakness is.",
			decline = "Am I asking too much?\r\nI-I'm so sorry.",
		},
		{
			quest = maple.quest.drakeAttack3,
			lines = {
				"Hello #b#h0##k.\r\nThank you for helping me out with all my monster troubles.",
				"You really know how to push past your fears. It's pretty inspiring.\r\nIf only the #r#o6130100##k monsters weren't still lurking around.",
				"They say that the #r#o6130100##k breathes fire at anybody unlucky enough to walk past its cave.\r\nAs if the teeth didn't make it scary enough! What should I do?",
			},
			question = "I'll never be a real warrior if I can't take on a #r#o6130100##k.\r\nCould you possibly figure out what the #b#o6130100#'s weakness#k is?",
			accepted = "Thank you so much!\r\nI think if you catch #r40 #o6130100# monsters#k, you'll figure out how they tick.",
			decline = "I guess the #r#o6130100##k is too much. I'm sorry for asking...",
		},
		{
			quest = maple.quest.drakeAttack4,
			lines = {
				"How are you doing these days, #b#h0##k?\r\nYou didn't hurt yourself on any hunts lately, did you?",
				{ me = "#bI'm fine.#k" },
				"I'm glad to hear it.\r\n#b#h0##k, if you venture deeper into the cave, you'll encounter the #r#o6230600##k, which is way scarier than the #o6130100#. I just wanted to tell you to be careful.",
				{ me = "#bDon't worry, it's not a problem.#k" },
			},
			question = "Huh? You're gonna hunt #r#o6230600##k monsters? D-do you think you could maybe teach me?",
			accepted = "Thank you! Thank you so much!\r\nAfter catching #r40 #o6230600# monsters#k, dealing with a few #o6230600# will be easy. I'll be waiting for you!",
			decline = "Oh... I see. It's okay, I get it.",
		},
		{
			quest = maple.quest.drakeAttack5,
			lines = {
				"#b#h0##k, you'll never believe how strong I've gotten.\r\nI'm using the tips you gave me to train.\r\nWhen you beat up that #o6230600#, it reminded me of my older brother.",
			},
			question = "I have one last favor to ask.\r\nCould you please defeat the #r#o6230601##k, the most powerful of the monsters?",
			accepted = "Thank you! Thank you so much!\r\nI knew you would say yes.\r\nPlease defeat #r50 #o6230601# monsters#k and tell me what you find out!",
			decline = "I thought you'd be able to defeat the #r#o6230601##k...",
		},
	},
}

local gwin: Route = {
	npc = maple.npc.gwin,
	finish = {
		{
			quest = maple.quest.darkSource,
			lines = {
				"Urghhhh...",
				{ me = "#bHey, I'm pretty sure you're not supposed to sleep here.#k" },
				"Whaa... Urgh... You think this is me relaxing?! Aah...",
				{ me = "#bWell, look at you! If you're not sleeping, then what are you doing?#k" },
				"I was attacked, you fool! The evil monsters of the Cursed Temple... Argh...",
				{ me = "#bEvil monsters? Do they have an evil aura?#k" },
				"Do they ha...? Are you stupid? THEY ARE EVIL! #o6230100#, #o7130100#, #o7130101#, and #o8130100# are ALL EVIL. And #o8130100# is extra evil!",
				{ me = "#bAll right, then. I know what I'm Kaisering next.#k" },
			},
			closing = "Kaisering? If that's anything like fighting, you're in for a world of hurt. Don't do it!",
			notYet = "Urghhhh...",
		},
	},
	offer = {},
}

local neinheart: Route = {
	npc = maple.npc.neinheart,
	finish = {
		{
			quest = maple.quest.approachOfTheAlliance,
			lines = {
				"Welcome to Ereve. I'm glad you could make it.",
				{ me = "#bYeah...what's with all the knights? Is this a trap? I don't like traps.#k" },
				"Oh, goodness, not at all. Hah. Please excuse us...we take our security very seriously, but you have nothing to fear.",
				{ me = "#bHm...you guys don't feel evil. Fair enough. So, what did you want to talk about?#k" },
				"As you know, we are the Cygnus Knights. Our organization opposes the ultimate evil of Maple World, the Black Mage. Recently, the forces of the Black Mage have grown greatly, inspiring us to form a world-wide alliance.",
				{ me = "#bBlack Mage...?#k" },
				"We've asked you here to invite you to join our alliance. You are clearly powerful, and appear to be a champion of justice.",
				{ me = "#bAn alliance? Hmmm...#k" },
				"Is this a difficult decision for you?",
				{ me = "#bWell, I've never heard of this Black Mage guy. Also, I represent Nova here on Maple World, so I need to really think about things like this before I decide.#k" },
				"Indeed. In that case, I apologize for rushing you, and encourage you to consider our proposition. We both have much to gain.",
			},
			closing = "Just a moment. It seems #p1101001# has something to tell you.",
			notYet = kNotNow,
		},
		{
			quest = maple.quest.newAlliance,
			lines = {
				"Welcome. I trust you have brought good news?",
			},
			closing = "Excellent. This is a golden opportunity for both of our worlds. I will inform the Alliance and begin formalizing the arrangement. Thank you for your part in this, Kaiser.",
			notYet = kNotNow,
		},
	},
	offer = {
		{
			quest = maple.quest.approachOfTheAlliance,
			lines = {
				"Greetings, mystic adventurer. I am #p1101002#, the strategist of the Cygnus Knights. I have some important matters to discuss with you. Shall we?",
				{ me = "#bCygnus Knights? I heard you guys used to rule this world back in the day. I'm Kaiser. What's on your mind?#k" },
			},
			question = "I've heard of your exploits, and I believe you are the right person to help Maple World face our troubles. Would you be willing to come to #m130000000#?",
			accepted = "Superb. I will be waiting for you.",
			decline = "Very well. Until next time.",
		},
		{
			quest = maple.quest.blackMageLaboratory,
			lines = {
				"Kaiser... I know you are busy, but I have something to say.",
				{ me = "#bWhat's the matter?#k" },
			},
			question = "The Black Mage Laboratory has been discovered at #m261000000#. The investigation team has already completed their sweep, and found something you might be interested in. Would you like to hear about it?",
			accepted = "There were many interesting documents. We sent a copy on to Nova, but I wanted to show you this myself.",
			decline = "Later, then?",
		},
	},
}

local shinsoo: Route = {
	npc = maple.npc.shinsoo,
	finish = {},
	offer = {
		{
			quest = maple.quest.justLikeMagnus,
			lines = {
				"Eh? You...look like Magnus. What are you doing here?",
				{ me = "#bMagnus? Magnus! Who are you? How do you know Magnus? Speak!#k" },
				"Relax, relax. I thought you had some ties to Magnus. He was a commander under the Black Mage long, long ago. It's quite strange, how much you look like him...",
				{ me = "#bMagnus was here?! Hmmm...with the portals between Grandis and Maple World, I suppose it's possible...#k" },
				"I don't know much about Magnus, but I recall him being terribly arrogant...he cared only about his power, and smashing his foes. He vanished after the Black Mage was sealed.",
				{ me = "#bWhen was the Black Mage sealed?#k" },
				"It was a few centuries ago. I don't know exactly when.",
				{ me = "#bHuh... We still don't know much about Magnus, and he only took Heliseum a few decades ago...the timeline doesn't fit.#k" },
				"You keep talking about Magnus...how do you know him?",
				{ me = "#bOh, right. My name is Kaiser. I am a warrior of Nova, from the world of Grandis. Magnus was an exiled warrior of Nova, but he returned to conquer our capital. He is the great disgrace of our race, and my eternal enemy.#k" },
				"Ohh...so, you're not from around here.",
				{ me = "#bIt looks like the Cygnus Knights and Nova have a mutual enemy in Magnus. He served your Black Mage, just as he does our Darmoor...#k" },
				"Darmoor?",
				{ me = "#bHe is one of the Transcendents ruling over Grandis. As the Transcendent of Life, he's trying to seize control of all life on Grandis. Nova fights endlessly against him.#k" },
				"The situation on Grandis sounds dire indeed. We could help you, if you wish.",
				{ me = "#bOh, that's good to hear! I need to take your offer to the Council, but I'm sure they'll be interested. I'll return soon with our response.#k" },
			},
			question = "Then, I will be looking forward to it.",
			decline = "Do you need anything else?",
		},
	},
}

local beldar: Route = {
	npc = maple.npc.beldar,
	finish = {
		{
			quest = maple.quest.justLikeMagnus,
			lines = {
				"Welcome, Kaiser. How has your journey been?",
				{ me = "#bOh man, where should I start? When I first arrived...#k" },
				"Interesting. So, these Cygnus Knights wish to ally with us. But are they trustworthy? And, more importantly, are they powerful?",
				{ me = "#bI'm not sure about their power, but I think they can be trusted. They have a good aura.#k" },
				"That's not enough for us. You didn't find any Transcendents?",
				{ me = "#bEr, no.#k" },
				"Blast. I am certain there is a Transcendent on this Maple World. Still, we can use any help we can get...",
				{ me = "#bWell, I DID hear about a Transcendent...one like Darmoor. The people of Maple World are fighting their Transcendent, the Black Mage. If we ally with them, they'll need our help in return.#k" },
				"What? This is unexpected. I had hoped to ally with a Transcendent, but not one that has fallen to evil. Kaiser, what is your assessment of the situation?",
				{ me = "#bWe can't join with anyone as bad as Darmoor. I think the Cygnus Knights would make great allies. I like them.#k" },
			},
			closing = "We had hoped to launch our attack on Tyrant's Castle as soon as possible, which means we need reinforcements quickly. This might just be the break we need. Good work, Kaiser. I'll gather the Council, and we'll have a response ready for you to take back soon.",
			notYet = kNotNow,
		},
	},
	offer = {
		{
			quest = maple.quest.newAlliance,
			lines = {},
			question = "Kaiser. The Council has reached a decision.",
			accepted = "We have agreed to ally with the Cygnus Knights, despite the dangers of going to war with two Transcendents. Please inform the Cygnus Knights of our decision.",
			decline = "Wait, don't you want to hear the decision?",
		},
	},
}

local kylan: Route = {
	npc = maple.npc.kylan,
	finish = {
		{
			quest = maple.quest.analyzingTheEvil,
			lines = {
				"Hey, it's been awhile. What brings you all the way here?",
				{ me = "#bMan, I did some crazy stuff in Maple World, and found this #t4033377#...#k" },
				"Whoo, this looks evil. I'll get right on it.",
			},
			closing = "Well, it's definitely different from the Specters. I'm sure it didn't come from Darmoor, so we're good there. Thanks for bringing this by.",
			notYet = "You don't have the #b#t4033377##k with you? The monsters of the Cursed Temple in #m105000000# still carry that evil.",
		},
		{
			quest = maple.quest.orbisCloudPiece,
			lines = {
				"Greetings, Kaiser. Were you able to find anything?",
			},
			closing = "This is mystical matter. It feels...fluffy. I will analyze it.",
			notYet = "What's going on, Kaiser? You don't have anything for me, huh?",
		},
		{
			quest = maple.quest.desertScarf,
			lines = {
				"This is...a smelly scarf. Why should I care?",
			},
			closing = "A lizard in a hot desert was wearing this thing? Those lizards must be out of their minds. I don't feel any magical energy on it, but I'll examine it anyway.",
			notYet = "Were you able to get anything?",
		},
	},
	offer = {},
}

local fenelle: Route = {
	npc = maple.npc.fenelle,
	finish = {
		{
			quest = maple.quest.toFenelle,
			lines = {
				"Greetings, Kaiser.",
				{ me = "#bHey, did you get that huge document on the Transcendents from Maple World?#k" },
				"Yes. The big takeaway was how something strange seems to happen when Transcendents use each others' powers.",
				{ me = "#bYeah. Stealing the Transcendent of Time's power seems to be the big one.#k" },
				"When Darmoor confined Chronica and used Chronica's power, the Interdimensional Portals began appearing all across Grandis. One of those also appeared here at #m400000001#. And Magnus disappeared from Maple World when the Black Mage took Rhinne's power, right?",
				{ me = "#bSo, the Interdimensional Portals appear when other Transcendents uses the power of the Transcendent of Time?#k" },
				"I believe that is the case. Maybe Magnus returned to this place through the Interdimensional Portal created when the Black Mage used Rhinne's power. That might also account for the time gap between him leaving Maple World and arriving here.",
				{ me = "#bBut...they didn't find the Interdimensional Portal on Maple World until now.#k" },
				"That must be because that power was sealed along with the Black M...oh. Oh, no.",
				{ me = "#bHm? What is it?#k" },
				"If...if the Interdimensional Portal has appeared just now on Maple World...",
				{ me = "#b...The seal on the Black Mage has been broken!?#k" },
				"That's the only explanation I have. I don't know how it broke, but you can't explain the portal otherwise. We must let the Alliance know about this.",
			},
			closing = { me = "#bI guess things have gotten a lot more serious than we expected. Maple World is facing the return of their biggest threat, and we're preparing to attack ours. I better get ready to dish out some serious beatdowns.#k" },
			notYet = kNotNow,
		},
	},
	offer = {},
}

-- Each returns true when the click was a step of the chain and the talk is done
function maple.ilji(npc: Npc, user: User): boolean
	return route(npc, user, ilji)
end

function maple.gwin(npc: Npc, user: User): boolean
	return route(npc, user, gwin)
end

function maple.neinheart(npc: Npc, user: User): boolean
	return route(npc, user, neinheart)
end

function maple.shinsoo(npc: Npc, user: User): boolean
	return route(npc, user, shinsoo)
end

function maple.beldar(npc: Npc, user: User): boolean
	return route(npc, user, beldar)
end

function maple.kylan(npc: Npc, user: User): boolean
	return route(npc, user, kylan)
end

function maple.fenelle(npc: Npc, user: User): boolean
	return route(npc, user, fenelle)
end

return maple
