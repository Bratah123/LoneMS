--!strict
-- The Shade's Maple World arc 38031-38058: the hero visits, their NPC talks, the strait, the vaults and the Lupins
local direction = require("lib/direction")
local shade = require("lib/shade")

local maple = {}

local quests = shade.quest
local fields = shade.field
local npcs = shade.npc

maple.kSharedInstance = 0

maple.event = {
	snowball = "shade_snowball",
	vaults = "shade_vaults",
	lupin = "shade_lupin",
}

-- Quest.wz rewardSummary 5000 of 38035 Rebuilding, whose act gives none
maple.rebuildingExp = 5000

-- QuestEx key of a quest's npcSpeech progress, a / list of npc * 10 + order
local kNpcSpeechKey = "NpcSpeech"
-- The 38058 end demand value (QuestRecordAndOption)
maple.lupinsClear = "clear2"

-- Camila's 38032 order 2 entry, client hidden by her Npc.wz condition2
local kCamilaSpeech = "10121082"

-- A mid-script gift the entry records first: given again on a plain click
type SpeechGift = { quest: number, speech: string, item: number, text: string }

local speechGifts: { [number]: SpeechGift } = {
	[npcs.bruce] = {
		quest = quests.stanMap,
		speech = "10121114",
		item = shade.item.stanMap,
		text = "Did you lose Stan's #t4034060#? Lucky for you, I made a copy. Take it to #bChief Stan#k this time.",
	},
	[npcs.fountainPillar] = {
		quest = quests.fountainWater,
		speech = "10332201",
		item = shade.item.fountainWater,
		text = "(The fountain still shimmers. You scooped up some more #t4034075#.)",
	},
}

-- The 38048 round: 60 s, 5 snowballs every 2 s, each hit 10% of max HP
maple.snowball = {
	waves = 30,
	waveSeconds = 2,
	perWave = 5,
	-- The last wave's fall before the round ends
	settleSeconds = 3,
	damagePercent = 10,
	-- 914050002's floor at y 245 spans x -855..585, its view starts at y -500
	minX = -820,
	maxX = 550,
	skyY = -500,
	floorY = 245,
	minSpeed = 250,
	maxSpeed = 400,
	-- The delay between the atoms of one wave, in ms
	stagger = 300,
	speedFactor = 1,
	straightDown = 0,
	-- Effect/BasicEff.img/ObtacleAtom 39-41, the large, medium and little snow
	kinds = {
		{ type = 39, radius = 20 },
		{ type = 40, radius = 15 },
		{ type = 41, radius = 10 },
	},
	timeLimit = 180,
}

-- Record 38905 shows a penguin: Npc.wz big 1 / 2, average 3 / 4, small 5 / 6
local iglooRounds = { { 1, 2 }, { 3, 4 }, { 5, 6 } }
-- Each value's penguin stands at this igloo (eunwol_igloo1 .. 3)
local iglooOfPenguin = { [1] = 2, [2] = 3, [3] = 3, [4] = 1, [5] = 2, [6] = 1 }

maple.vault = {
	fields = {
		fields.orbisVaultEntrance,
		fields.orbisVault,
		fields.ariantVault,
		fields.ariantRoom,
		fields.leafreVault,
		fields.leafreRoom,
		fields.phantomRoom,
	},
	timeLimit = 60 * 60,
	-- On 915020201's floor at y 120, where Phantom stands in 915020202
	phantomX = -37,
	phantomY = 118,
}

maple.lupin = {
	fields = { fields.forestEdge, fields.forest, fields.laniaHome },
	timeLimit = 30 * 60,
	-- On 910141101's floor at y -32, x -720..1073, east of Lania
	x = { -150, 100, 350, 600, 850 },
	y = -32,
	-- The pause after the last Lupin before the walk home
	homeSeconds = 2,
}

local kComeBack = "Come back when you're ready."
local kRoom = "Make some room in your inventory and talk to me again."

export type Line = string | { me: string }

type Side = {
	pages: { Line },
	yes: { Line }?,
	no: Line?,
}

type Talk = {
	start: Side?,
	finish: Side?,
}

-- Quest.wz Say.img of the arc, page for page
local talks: { [number]: Talk } = {
	[38031] = {
		start = {
			pages = { { me = "This is Maple World, no doubt. Ahh, finally people that look like me! Still, something is different. I should talk to the townspeople for some information." } },
			yes = { { me = "I'm getting nervous just thinking about talking to other humans. Oh wait... I'm human too." } },
			no = { me = "...Or maybe I should look around first. It's been a long, strange trip to get here." },
		},
		finish = {
			pages = { "Who are you? You one of those bothersome foreigners again? You better not cause any trouble around here!" },
		},
	},
	[38032] = {
		start = {
			pages = {
				"Why are you asking where you are? This is Henesys, cornerstone of Maple society! You must either be joking or... Huh, you look serious.",
				"Alright, I'll play your little game. Henesys is a town just below the Six Path Crossway. Now that is... You see, it connects... Blast it, I could really use a map for this. Go to my house and fetch me my #r#t4034060##k.",
			},
			yes = { "Go see my wife, #bMrs. Ming Ming#k, and get my #r#t4034060##k. I can't do it without that map. Tell her I sent you... and that I'm sorry about our anniversary. Again." },
			no = "I can't explain any further without my map. I don't have much of a mind for place names. Besides Henesys.",
		},
		finish = {
			pages = { "Did you get the #r#t4034060##k? You took so long I thought you were drawing a map of your own. Which would completely defeat the purpose!" },
			yes = { "Oh... I guess getting the map was harder than I expected. Alright then, you deserve a quality explanation." },
		},
	},
	[38033] = {
		finish = {
			pages = { "You're here to see Athena Pierce? That's me. Who are you?" },
		},
	},
	[38034] = {
		finish = {
			pages = {
				"...And that is how the heroes who succeeded in sealing the Black Mage were cursed and sealed in ice.",
				{ me = "I can't... I can't believe it. For me it has only been one year. But you said this happened centuries ago? Then what happened to them? Are they still trapped in ice?" },
				"All the curses have been lifted. We don't exactly know why or how, but it must be linked to the revival of the Black Mage. The five heroes are much weaker now, so they're roaming Maple World to rebuild their skills.",
				{ me = "(They're alive? Finally, some good news. If I were the only one alive... I would have gone insane.)" },
			},
		},
	},
	[38035] = {
		start = {
			pages = {
				{ me = "But I need to see Freud. Is he still studying the dragons in Leafre? I should head there now." },
				"Freud is... Look, Ossyria is not as you remember it. The monsters there would tear you apart. They probably don't even look as they once did.",
				"You should stay and train your skills. I'll let you know if I hear from any of the heroes.",
			},
			yes = { "You've made the right decision. Please wait for me to contact you." },
			no = "There's no need to rush. I know this is difficult to take in, but what you need is more time to get yourself together.",
		},
	},
	[38036] = {
		start = {
			pages = { "Shade, I should have told you this earlier... I thought about it over and over, and I don't think I can hide it from you anymore. If you're not busy, can you come see me?\r\n#r(You will be moved directly to the map if you accept.)#k" },
			no = "I guess I can't force you to come right now, but please do when you get the chance. This can't wait any longer.",
		},
		finish = {
			pages = { "Did you get to know Maple World a little better during your stay? You already seem much stronger. You probably tried even harder for your... friends..." },
		},
	},
	[38037] = {
		start = {
			pages = {
				"You must have been so shocked to learn how much time had passed here. To tell you something like this... I just couldn't do it. So I wanted you to have some time to adjust, to get settled in your new life. I think... I can tell you now.",
				"Freud... I'm so sorry, but he's gone.",
				{ me = "...Wait, what are you talking about? I thought you said the heroes were trapped in ice, from the Curse of the Black Mage." },
				"Yes, but Freud was able to avoid it. His Onyx Dragon, Afrien, took the curse in place of Freud. He escaped the curse, but that was hundreds of years ago. He was only human...",
				{ me = "So you're saying he passed away." },
				"...Probably. After the other heroes were trapped, he roamed the world, telling their story to the people. I... don't know why he never mentioned you. But even if he was the Great Magician, he couldn't escape time.",
				{ me = "No... Freud. I can't believe that I'll never see that stupid smile again..." },
				"Afrien awoke from the curse eventually, but an Onyx Dragon alone... Do you want to go see him? Maybe Afrien can tell you more. \r\n#r(You will be moved directly to the map if you accept.)#k",
			},
			no = "I'm sorry. I wanted to tell you sooner, but I just didn't know how.",
		},
	},
	[38038] = {
		finish = {
			pages = { "I'm sorry you came all the way here for nothing... The least I can do is send you back to the #rSix Path Crossway#k. I have that power, at least! \r\n#r(You will be moved to the map immediately. Press ESC if you do not want to be moved.)#k" },
		},
	},
	[38041] = {
		start = {
			pages = {
				"Did you find Afrien? Yeah... He's been getting worse and worse ever since the curse was broken. Anyway Shade, I think it'd be best to go to Elluel if you want to meet Mercedes.",
				"Mercedes is currently adventuring, but she stops by Elluel now and then. The town might be a little gloomy because of the curse, but I'm sure they'll treat you right if they know you're a friend of Mercedes.",
				"Go to Elluel and meet #rPhilius#k. I've already told him about you. The road to Elluel is quite complicated, so I'll send you near the town. Do you want to go there right now?\r\n#r(You will be moved directly to the map if you accept.)",
			},
			no = "I can't tell you where Mercedes is. Even if I hear something, by the time I get back to you she'll have moved on.",
		},
		finish = {
			pages = { "This is the domain of the elves. What brings you here, human?" },
			yes = { "Athena Pierce? Ah, you must be Shade. She told me about you." },
		},
	},
	[38042] = {
		start = {
			pages = { "The curse of the Black Mage? Oh goodness, we settled that bit of nastiness long ago. Elluel is doing better than ever. Our young queen Mercedes is even here right now, checking on us. She's at the #rRoyal Chamber#k if you wish to meet her." },
			yes = { "I'm sure the queen will be most happy to see an old friend. The Royal Chambers are just ahead." },
			no = "Is this your first time in Elluel? You should have a look around. I am proud to say it is the most beautiful town in the world.",
		},
		finish = {
			pages = { "Hello, dear friend! Goodness, it's been ages since we last met, hasn't it? How have you been? Tell me all about your adventures..." },
		},
	},
	[38043] = {
		finish = {
			pages = { { me = "The curse of the Black Mage wasn't lifted at all, then. It seems more like everyone here is stuck in an unwaking dream." } },
		},
	},
	[38044] = {
		start = {
			pages = {
				{ me = "Philius, Philius! Ahh, it's no use. I can't just shake him out of an enchanted dream. They seem to know they're dreaming, and yet... I must do something." },
				{ me = "Mercedes mentioned the #b#m101050020##k... Water that washes away all bad things. I wonder if that would awaken the elves." },
			},
			yes = { { me = "I must find the #rFountainhead Pillar#k first. They said it was at the highest point in Fairy Forest, so it should be this way." } },
		},
		finish = {
			pages = { { me = "(You sprinkled #r#t4034075##k on Philius.)" } },
			yes = {
				"Mercedes... Mercedes!",
				{ me = "Are you okay? I'm guessing you were having a nightmare from all the cold sweats. It seemed like the other elves were having better dreams than you." },
				"Dream? Was I... dreaming? Wait, you are...",
			},
		},
	},
	[38045] = {
		start = {
			pages = {
				"Then that means we were lost in a dream someone else created. We are elves, supposed seers of truth. I am terribly ashamed, doubly so upon hearing of this vile impostor.",
				"I discovered a letter from Athena Pierce, saying you are a friend of our ruler? I am afraid she is still traveling to regain her powers. I can't say when Mercedes will return, but I will contact you the moment she does.",
			},
			yes = { "Our ruler will be quite happy that her old friend is here. Mercedes is very warm-hearted, as I'm sure you already know." },
			no = "Ah, then would you like to wait for our queen here? A guest of Mercedes is a guest of ours. Please, make yourself at home.",
		},
		finish = {
			pages = { "Please visit Elluel again soon. I apologize for being a poor host, incapaciatated as I was. Next time I hope to greet you better." },
			yes = { "Thank you again for your help. We will also tell Mercedes about your work." },
		},
	},
	[38046] = {
		start = {
			pages = {
				"I heard you were a huge help in Elluel. I am so glad you were there at just the right time. On behalf of the elves, I would like to thank you personally.",
				"Actually, I heard that Aran has returned to Rien. But Aran is... Never mind. You'll meet her soon, so it's best for you to hear it from her. I'll send you to Rien. Are you ready?\r\n#r(You will be moved to the map if you accept the quest.)#k",
			},
			no = "Are you busy? You must hurry, for Aran might leave town again.",
		},
		finish = {
			pages = { "Hello. Athena Pierce told me to expect you." },
		},
	},
	[38047] = {
		start = {
			pages = {
				"Aran's friend? Are you one of the heroes that fought the Black Mage hundreds of years ago? I see. Aran is... Well, I'll show you. Here, get on this boat.",
				"I asked #rPuro#k for a boat to take you to Aran. Hop on.",
			},
			yes = { "Just #rbe careful of wooden boards and other stuff in the ocean#k. Running into them might kinda sink your boat." },
			no = "Um... I hope you're not wanting me to go with you. Do I look like I have free time?",
		},
	},
	[38053] = {
		finish = {
			pages = {
				{ me = "This is pretty well-built. Phantom wasn't lying when he said he put a lot of money into it. I don't think I should try smashing it..." },
				"Voice... Confirmation...",
				{ me = "Uh-oh! I should go, I don't want it to attack me..." },
				"Voice confirmed. Entry granted.",
				{ me = "...Huh?" },
			},
		},
	},
	[38056] = {
		start = {
			pages = { "Shade, I searched for Luminous as you asked. It isn't much, but I received word from #rGrendel the Really Old#k in the #b#m101000003##k of Ellinia that he saw Luminous not long ago. Do you want to meet him?\r\n#r(You will be moved directly to the map if you accept.)#k" },
			no = "This is all I know.",
		},
		finish = {
			pages = { "Are you here to become a Magician?" },
		},
	},
	[38057] = {
		start = {
			pages = {
				"If you don't want to become a magician, what brought you here? You want to find Luminous? Oh, I hope this isn't about some world-threatening doom again...",
				"If it's personal business, I won't ask. Besides, I don't know where he lives either. However, I know a girl who lives with him. It's about time for her to drop by... Do you want to meet her?",
			},
			yes = { "Ah, there she is, right on time. She comes here to borrow a book every day. See if she'll help you." },
			no = "I know nothing more about Luminous than what that girl tells me. I only know that he lives near Ellinia.",
		},
	},
}

-- What an NPC says while one of its started steps cannot end yet
local waiting: { [number]: string } = {
	[38032] = "You have to bring me my #r#t4034060##k so I can explain better. That's what you want, right?",
	[38033] = "Athena Pierce is at the Bowman Instructional School. She's busy teaching new bowmen, so don't take up too much of her time.",
	[38041] = "Go to Elluel and meet #rPhilius#k.",
	[38042] = "Mercedes is at the #rRoyal Chamber#k.",
	[38044] = "(Philius has fallen into a deep sleep. He sounds like he is having a nightmare.)",
	[38046] = "You couldn't meet Lilin? Then forfeit the quest and start again.",
	[38047] = "I asked #rPuro#k for a boat to take you to Aran. Hop on.",
	[38057] = "That girl is the only way to reach Luminous. I can only help you this much.",
}

local function textOf(line: Line): (string, boolean)
	if type(line) == "string" then
		return line, false
	end
	return line.me, true
end

local function sayLine(npc: Npc, line: Line, last: boolean)
	local text, me = textOf(line)
	if last then
		npc:sayOk(text, { playerSpeaks = me })
	else
		npc:sayNext(text, { playerSpeaks = me })
	end
end

-- Next on each line, OK on the last
function maple.talk(npc: Npc, lines: { Line })
	for index, line in lines do
		sayLine(npc, line, index == #lines)
	end
end

-- Next on every line: a dialog the script goes on after
function maple.lead(npc: Npc, lines: { Line })
	for _, line in lines do
		sayLine(npc, line, false)
	end
end

-- The quest window's offer as a talk: pages, accept, start, answer
function maple.offer(npc: Npc, quest: Quest): boolean
	local talk = talks[quest.id]
	local side = if talk ~= nil then talk.start else nil
	if side == nil or #side.pages == 0 then
		if not npc:askAccept(`Will you take on #b{quest.name}#k?`) then
			return false
		end
	else
		local pages = side.pages
		for index = 1, #pages - 1 do
			sayLine(npc, pages[index], false)
		end
		local text, me = textOf(pages[#pages])
		if not npc:askAccept(text, { playerSpeaks = me }) then
			local no = side.no
			if no ~= nil then
				sayLine(npc, no, true)
			end
			return false
		end
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
		return false
	end
	local yes = if side ~= nil then side.yes else nil
	if yes ~= nil then
		maple.talk(npc, yes)
	end
	return true
end

-- The quest window's end as a talk: the pages, the act, then the closing lines
function maple.finish(npc: Npc, quest: Quest): boolean
	local talk = talks[quest.id]
	local side = if talk ~= nil then talk.finish else nil
	local yes = if side ~= nil then side.yes else nil
	if side ~= nil then
		local pages = side.pages
		for index, page in pages do
			sayLine(npc, page, yes == nil and index == #pages)
		end
	end
	if not quest:complete() then
		npc:sayOk(kRoom)
		return false
	end
	if yes ~= nil then
		maple.talk(npc, yes)
	end
	return true
end

local function inList(list: string, token: string): boolean
	for entry in string.gmatch(list, "[^/]+") do
		if entry == token then
			return true
		end
	end
	return false
end

function maple.speechTalked(user: User, questId: number, token: string): boolean
	return inList(user:questEx(questId, kNpcSpeechKey), token)
end

-- LP 828 on Camila while 38032's order 2 is pending: Npc.wz hides her
function maple.showCamila(user: User)
	if user.fieldId ~= fields.henesys or user:questState(quests.stanMap) ~= shade.kStarted then
		return
	end
	if not maple.speechTalked(user, quests.stanMap, kCamilaSpeech) then
		user:showNpc(npcs.camila, true)
	end
end

-- An npcSpeech script's gift, given once: the entry is recorded before it runs
function maple.speechGift(npc: Npc, user: User, itemId: number, lines: { Line }, closing: string)
	if not shade.isAdvanced(user) then
		return
	end
	maple.lead(npc, lines)
	if user:hasItem(itemId) then
		npc:sayOk(closing)
		return
	end
	if not user:exchange({ [itemId] = 1 }) then
		npc:sayOk("Make a free Etc. inventory slot, then talk to me again.")
		return
	end
	npc:sayOk(closing)
end

-- q38044_midNPC3 .. 5: the water wakes one elf, record 38904 its look
function maple.wakeElf(npc: Npc, user: User, dream: number, line: string)
	if not shade.isAdvanced(user) or user:questState(quests.fountainWater) ~= shade.kStarted then
		return
	end
	npc:sayNext("(You sprinkled #r#t4034075##k on the sleeping elf.)", { playerSpeaks = true })
	shade.setRecord(user, shade.record.elfDream, tostring(dream))
	npc:sayOk(line)
end

-- A plain click after the entry was talked, while its gift is lost
function maple.regiveSpeechItem(npc: Npc, user: User): boolean
	local gift = speechGifts[npc.id]
	if gift == nil or not shade.isAdvanced(user) or user:questState(gift.quest) ~= shade.kStarted then
		return false
	end
	if user:hasItem(gift.item) or not maple.speechTalked(user, gift.quest, gift.speech) then
		return false
	end
	if not user:exchange({ [gift.item] = 1 }) then
		npc:sayOk("Make a free Etc. inventory slot, then talk to me again.")
		return true
	end
	npc:sayOk(gift.text)
	return true
end

-- Ends the cursed Elluel sky (38902) once 38045 is done
function maple.endCursedSky(user: User)
	if user:questState(quests.philius) ~= shade.kCompleted then
		return
	end
	local sky = user:quest(shade.layer.cursedSky)
	if sky.state == shade.kStarted then
		sky:forceComplete()
	end
end

local function showWorldMap(user: User, layers: { number }, durationMs: number)
	for _, layer in layers do
		user:showDirectionEffect(`Effect/Direction15.img/effect/story/worldmap/{layer}`, durationMs, 0, -150)
	end
end

-- The worldmap layers stay up through the page that names them
local kWorldMapMs = 20000

-- q38033s, Chief Stan opens the Maple Map and points to Ossyria
function maple.youngAthena(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	direction.begin(user, { lock = false })
	npc:sayNext("Now let's open this map, and I'll elaborate on what I was talking about earlier.")
	showWorldMap(user, { 0 }, kWorldMapMs * 3)
	npc:sayNext("This, is Maple World. You see this island right here? That's Victoria Island. Henesys is right here, on the south side of Victoria Island.")
	showWorldMap(user, { 1 }, kWorldMapMs)
	npc:sayNext("Leafre? It's in Ossyria continent, over the sea. El Nath is right here, and Nihal Desert is right there.")
	showWorldMap(user, { 2, 3, 4 }, kWorldMapMs)
	local accepted = npc:askAccept("So, you must come from Ossyria. There's someone, an elf, who came from Ossyria, too. Her name is #rAthena Pierce#k... Do you want to meet her?")
	if accepted and quest:start() then
		npc:sayNext("(#rAthena Pierce#k? Is he talking about the little kid that used to follow me around? I guess she was headed to Victoria Island on the rescue ship. She must have settled down there. Maybe she'll know something about Mercedes.)", { playerSpeaks = true })
		npc:sayOk(waiting[quests.youngAthena])
	else
		npc:sayOk("Come back when you want to hear the rest.")
	end
	direction.finish(user)
end

-- q38034s, Athena Pierce is the little elf, centuries later
function maple.differentTime(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	maple.lead(npc, {
		"A young elf named Athena Pierce... I believe I'm the only elf with that name. And I did come from Ossyria to Victoria Island to get away from the Black Mage...",
		{ me = "But she was so young. I'm sorry, but you couldn't..." },
		"Are you talking about the curse on the elves? Ah, I was lucky enough to avoid it. #rHundreds of years#k is enough time for an elf to mature, you know.",
		{ me = "A curse? Hundreds... of years? This makes no sense. The day Mercedes and the rest of us faced the Black Mage was the same day that little Athena Pierce got on the ship to Victoria Island." },
	})
	if not npc:askAccept("Then were you... Were you also under the Curse of the Black Mage? Listen to me carefully... It's been centuries since the day you were sealed. Do you understand? #r#eCenturies#k#n.") then
		npc:sayOk("I know it's hard to believe. Talk to me again when you're ready to hear it.")
		return
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
	end
end

-- q38035e, Athena Pierce sends the Shade to train on Victoria Island
function maple.rebuilding(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kStarted then
		return
	end
	maple.lead(npc, {
		"Would you mind helping us out while you train? It will help you adjust to this new Maple World.",
		"Didn't you hear of the troubles at the #rEllinel Fairy Academy#k? You should check it out.",
	})
	if not quest:complete() then
		npc:sayOk(kRoom)
		return
	end
	user:gainExp(maple.rebuildingExp, true)
	npc:sayOk("Use the Maple Guide function to get to #rEllinel Fairy Academy#k easily. I'll contact you again if something else happens.")
end

-- 38038's end at Evan: the act's transferField is the script's to apply
local function finishMeetingEvan(npc: Npc, user: User, quest: Quest)
	if maple.finish(npc, quest) then
		user:warp(fields.sixPath)
	end
end

-- q38038s, Evan stands between the Shade and Afrien
function maple.meetingEvan(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	maple.lead(npc, {
		"Stop right there! What business do you have here?",
		{ me = "I came to see Afrien, the Onyx Dragon. I was a friend of Freud's... a long time ago." },
		"A friend of Freud? Then you must know what Afrien means to us. But I'm sorry. Afrien isn't well. He has fallen into a deep sleep, and he can't talk to anyone right now.",
		{ me = "(The way he smiles with his eyes... He reminds me of Freud.)" },
	})
	if not npc:askAccept("Please, let him rest for now. Will you do that for me?") then
		npc:sayOk("Afrien needs his rest. Please don't disturb him.")
		return
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
		return
	end
	local started = user:quest(quest.id)
	if started:canComplete(npc.id) then
		finishMeetingEvan(npc, user, started)
	end
end

-- q38039e, the letter goes into the Glass Bottle
function maple.letterInBottle(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kStarted then
		return
	end
	if not quest:canComplete() then
		npc:sayOk("(I need a #t4034061# for my letter. There should be plenty of them at #bGold Beach#k.)", { playerSpeaks = true })
		return
	end
	npc:sayNext("(I wrote down everything I wanted to tell you, Freud. Now it goes into this bottle.)", { playerSpeaks = true })
	if not quest:complete() then
		npc:sayOk(kRoom)
		return
	end
	shade.payExp(user, quest.id)
	npc:sayOk("(All that's left is to find a beach to send it off from.)", { playerSpeaks = true })
end

-- q38043s, the impostor Mercedes cannot remember a thing
function maple.wellMetMercedes(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	maple.lead(npc, {
		"Is it really you? Oh, it has been so long! Come, sit with me. Let's enjoy the peace while it lasts.",
		{ me = "Mercedes! I'm so glad you're safe. Do you remember the day we all faced the Black Mage? What happened after the ice?" },
		"Hmm? Oh... yes, of course. That was such a long time ago, Shade. Let's not talk about such gloomy things.",
		{ me = "(Shade? And she can't remember any of the details... Something isn't right. This isn't Mercedes at all.)" },
	})
	if not npc:askAccept("Stay as long as you like. Everyone in Elluel is so happy now...") then
		npc:sayOk("Come back any time. Elluel is always peaceful.")
		return
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
	end
end

local function finishPhilius(npc: Npc, user: User, quest: Quest)
	if maple.finish(npc, quest) then
		maple.endCursedSky(user)
	end
end

-- q38050s, Aran has lost her memory and sends the Shade back
function maple.reunionAran(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	maple.lead(npc, {
		{ me = "Aran! It's me! I can't believe it's really you!" },
		"Huh? Um... who are you? Lilin says I was one of the heroes who fought the Black Mage, but the curse took my memories. I don't remember any of it.",
	})
	if not quest:start() then
		npc:sayOk(kComeBack)
		return
	end
	maple.lead(npc, {
		"Sorry, I don't recognize you. I'll come find you once my memory returns.",
		{ me = "Okay. I'll be waiting for you. You and Mercedes made a lot of food... I mean, it wasn't all that great but if we can do that again, I'll... I'll eat it. Just use less sugar next time." },
		"I cooked for you? Lilin told me I have no taste. But I'll give it a try. Gotta do something when the heroing business is done.",
	})
	npc:sayOk("I imagine your journey here wasn't easy. I'll send you back to the #rSix Path Crossway#k.\r\n#r(You will be moved to the map immediately. Press ESC if you do not wish to move.)#k")
	if user:quest(quest.id):complete() then
		user:warp(fields.sixPath)
	end
end

-- Where a vault quest left off, nil when none is open
function maple.vaultField(user: User): number?
	if user:questState(quests.phantomHideaway) == shade.kStarted then
		return fields.orbisVaultEntrance
	elseif user:questState(quests.ariantVault) == shade.kStarted then
		return fields.ariantVault
	elseif user:questState(quests.leafreVault) ~= shade.kNotStarted and user:questState(quests.phantomFight) ~= shade.kCompleted then
		return fields.leafreVault
	elseif user:questState(quests.phantomFight) == shade.kCompleted and user:questState(quests.phantom) == shade.kNotStarted then
		return fields.phantomRoom
	end
	return nil
end

-- q38051s, Athena Pierce cannot find Phantom: his Orbis vault
function maple.phantomHideaway(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	maple.lead(npc, {
		"Shade, I've been searching for Phantom, but no matter how hard I try, I can't find a single trace of him.",
		{ me = "Knowing him, he doesn't want to be found. But he used to keep a #rSecret Storage Room in Orbis#k... Maybe he's been there." },
	})
	if not npc:askAccept("Then go and see for yourself. I'll send you to his Secret Storage Room in Orbis.\r\n#r(You will be moved directly to the map if you accept.)#k") then
		npc:sayOk("Let me know when you want to look for Phantom.")
		return
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
		return
	end
	user:createInstance(maple.event.vaults, fields.orbisVaultEntrance)
end

local function returnToVault(npc: Npc, user: User): boolean
	local vault = maple.vaultField(user)
	if vault == nil then
		return false
	end
	if npc:askYesNo("You haven't found Phantom yet? Shall I send you back to his Secret Storage Room?") then
		user:createInstance(maple.event.vaults, vault)
	end
	return true
end

-- Lania hides once 38057 is done, so Grendel starts or reopens her forest
local function returnHome(npc: Npc, user: User): boolean
	local reunion = user:quest(quests.luminousReunion)
	local unstarted = reunion.state == shade.kNotStarted and reunion:canStart(npcs.lania)
	local unfinished = reunion.state == shade.kStarted and reunion.record ~= maple.lupinsClear
	if not unstarted and not unfinished then
		return false
	end
	if npc:askYesNo("Lania is still waiting for you near the forest outside Ellinia. Shall I send you to her?") then
		if unstarted and not reunion:start(npcs.lania) then
			npc:sayOk(kComeBack)
			return true
		end
		user:createInstance(maple.event.lupin, fields.forestEdge)
	end
	return true
end

-- q38058s, Lania takes the Shade home through the Lupin forest
function maple.luminousReunion(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kNotStarted then
		return
	end
	npc:sayNext("We live in the forest just outside Ellinia. Lately there have been a lot of #rLupins#k around our house, though...")
	if not npc:askAccept("Stay close to me, okay? Let's go see Luminous!") then
		npc:sayOk("Okay... Just talk to me when you want to go.")
		return
	end
	if not quest:start() then
		npc:sayOk(kComeBack)
		return
	end
	user:createInstance(maple.event.lupin, fields.forestEdge)
end

-- q38057e, Lania agrees to take the Shade to Luminous
function maple.girlWhoKnows(npc: Npc, user: User, quest: Quest)
	if quest.state ~= shade.kStarted then
		return
	end
	maple.lead(npc, {
		"Huh? You're looking for Luminous? ...Who are you?",
		{ me = "I'm an old friend of his. Grendel said you might know where he is." },
		"An old friend? Luminous never talks about his friends... But you don't look like a bad person.",
	})
	if not quest:complete() then
		npc:sayOk(kRoom)
	end
end

export type Handler = (npc: Npc, user: User, quest: Quest) -> ()

type Step = {
	quest: number,
	start: Handler?,
	finish: Handler?,
	started: Handler?,
}

local function offerQuest(npc: Npc, user: User, quest: Quest)
	maple.offer(npc, quest)
end

local function finishQuest(npc: Npc, user: User, quest: Quest)
	maple.finish(npc, quest)
end

-- An offer whose start act warps: a script start does not apply transferField
local function offerThenWarp(fieldId: number, portal: string?): Handler
	return function(npc: Npc, user: User, quest: Quest)
		if maple.offer(npc, quest) and user.fieldId ~= fieldId then
			user:warp(fieldId, portal)
		end
	end
end

local function sendAgain(question: string, fieldId: number, portal: string?): Handler
	return function(npc: Npc, user: User, quest: Quest)
		if npc:askYesNo(question) then
			user:warp(fieldId, portal)
		end
	end
end

local function startStanMap(npc: Npc, user: User, quest: Quest)
	if maple.offer(npc, quest) then
		maple.showCamila(user)
	end
end

-- 38031 is a window start: the player's own lines, then Stan ends it
local function offerAndFinish(npc: Npc, user: User, quest: Quest)
	if maple.offer(npc, quest) then
		local started = user:quest(quest.id)
		if started:canComplete(npc.id) then
			maple.finish(npc, started)
		end
	end
end

local routes: { [number]: { Step } } = {
	[npcs.chiefStan] = {
		{ quest = quests.chiefStan, start = offerAndFinish, finish = finishQuest },
		{ quest = quests.stanMap, start = startStanMap, finish = finishQuest },
		{ quest = quests.youngAthena, start = maple.youngAthena },
	},
	[npcs.athena] = {
		{ quest = quests.youngAthena, finish = finishQuest },
		{ quest = quests.differentTime, start = maple.differentTime, finish = finishQuest },
		{ quest = quests.rebuilding, start = offerQuest, finish = maple.rebuilding },
		{ quest = quests.bowmanSchool, start = offerThenWarp(fields.bowmanSchool), finish = finishQuest },
		{
			quest = quests.evanCave,
			start = offerThenWarp(fields.snowyForest),
			started = sendAgain("Do you want to go see Afrien now?", fields.snowyForest),
		},
		{ quest = quests.elluel, start = offerThenWarp(fields.closeToSky, "st00") },
		{
			quest = quests.lilin,
			start = offerThenWarp(fields.penguinPort),
			started = sendAgain("Lilin is waiting for you in Rien. Shall I send you there?", fields.penguinPort),
		},
		{ quest = quests.phantomHideaway, start = maple.phantomHideaway },
		{ quest = quests.grendel, start = offerThenWarp(fields.ellinia) },
	},
	[npcs.evan] = {
		{ quest = quests.meetingEvan, start = maple.meetingEvan, finish = finishMeetingEvan },
	},
	[npcs.philius] = {
		{ quest = quests.elluel, finish = finishQuest },
		{ quest = quests.mercedesSeat, start = offerQuest },
		{ quest = quests.wellMetMercedes, finish = finishQuest },
		{ quest = quests.fountainWater, start = offerQuest, finish = finishQuest },
		{ quest = quests.philius, start = offerQuest, finish = finishPhilius },
	},
	[npcs.mercedes] = {
		{ quest = quests.mercedesSeat, finish = finishQuest },
		{ quest = quests.wellMetMercedes, start = maple.wellMetMercedes },
	},
	[npcs.lilin] = {
		{ quest = quests.lilin, finish = finishQuest },
		{ quest = quests.boat, start = offerQuest },
	},
	[npcs.aran] = {
		{ quest = quests.reunionAran, start = maple.reunionAran },
	},
	[npcs.guardioso] = {
		{ quest = quests.leafreVault, finish = finishQuest },
	},
	[npcs.grendel] = {
		{ quest = quests.grendel, finish = finishQuest },
		{ quest = quests.girlWhoKnowsLuminous, start = offerQuest },
	},
	[npcs.lania] = {
		{ quest = quests.girlWhoKnowsLuminous, finish = maple.girlWhoKnows },
		{ quest = quests.luminousReunion, start = maple.luminousReunion },
	},
}

-- The first step this NPC can start or end, then the next one it can start
local function runSteps(npc: Npc, user: User, steps: { Step }): boolean
	for index, step in steps do
		local quest = user:quest(step.quest)
		local state = quest.state
		local start = step.start
		if state == shade.kNotStarted and start ~= nil and quest:canStart(npc.id) then
			start(npc, user, quest)
			return true
		end
		if state == shade.kStarted then
			local finish = step.finish
			if finish ~= nil and quest:canComplete(npc.id) then
				finish(npc, user, quest)
				local following = steps[index + 1]
				local after = if following ~= nil then following.start else nil
				if after ~= nil then
					local upcoming = user:quest(following.quest)
					if user:questState(step.quest) == shade.kCompleted and upcoming.state == shade.kNotStarted and upcoming:canStart(npc.id) then
						after(npc, user, upcoming)
					end
				end
				return true
			end
			local started = step.started
			if started ~= nil then
				started(npc, user, quest)
				return true
			end
			local line = waiting[step.quest]
			if line ~= nil then
				npc:sayOk(line)
				return true
			end
		end
	end
	return false
end

-- A Shade's step at this NPC. False for others and when none applies
function maple.npcTalk(npc: Npc, user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	if npc.id == npcs.chiefStan then
		maple.showCamila(user)
	end
	local steps = routes[npc.id]
	if steps ~= nil and runSteps(npc, user, steps) then
		return true
	end
	if npc.id == npcs.athena then
		return returnToVault(npc, user)
	end
	if npc.id == npcs.grendel then
		return returnHome(npc, user)
	end
	return false
end

-- Puro at Penguin Port: Lilin's boat, then the way back to the strait island
function maple.puro(npc: Npc, user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	maple.endCursedSky(user)
	local boat = user:quest(quests.boat)
	if boat.state == shade.kStarted and boat:getEx(shade.clear) ~= shade.clear then
		npc:sayNext("So you're the one Lilin rented my boat for. Riena Strait is rough, so keep an eye out for floating boards.")
		if npc:askYesNo("Shall we head out to the strait?") then
			user:warp(fields.strait)
		end
		npc:sayOk("The boat will be right here when you're ready.")
		return true
	end
	if boat.state == shade.kCompleted and user:questState(quests.reunionAran) ~= shade.kCompleted then
		if npc:askYesNo("Want to go back to that island in Riena Strait?") then
			user:warp(fields.straitIsland)
		end
	end
	return false
end

-- 101050100_PT: the dreaming Elluel from 38041 until Philius ends 38045
function maple.elluelGate(user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	maple.endCursedSky(user)
	local visit = user:quest(quests.elluel)
	if visit.state == shade.kNotStarted or user:questState(quests.philius) == shade.kCompleted then
		return false
	end
	if visit.state == shade.kStarted and visit:getEx(shade.clear) ~= shade.clear then
		visit:setEx(shade.clear, shade.clear)
		local sky = user:quest(shade.layer.cursedSky)
		if sky.state == shade.kNotStarted then
			sky:forceStart()
		end
		shade.setRecord(user, shade.record.elfDream, "1")
	end
	return user:warp(fields.elluelDream, "out00")
end

-- blackSlimeBoss: 38040's bottle goes from the Shade's Shady Beach
function maple.shadyBeach(user: User): boolean
	if not shade.isAdvanced(user) then
		return false
	end
	local bottle = user:quest(quests.shadyBeach)
	if bottle.state ~= shade.kStarted or bottle:getEx(shade.clear) == shade.clear then
		return false
	end
	return user:warp(fields.shadyBeach)
end

-- eunwol_sea, the shore of the Shade's Shady Beach
function maple.floatBottle(npc: Npc, user: User)
	local bottle = user:quest(quests.shadyBeach)
	if not shade.isAdvanced(user) or bottle.state ~= shade.kStarted then
		npc:sayOk("(The waves roll in and out.)", { playerSpeaks = true })
		return
	end
	maple.lead(npc, {
		{ me = "(The tide is going out. This is the place.)" },
		{ me = "Freud... wherever you are, I hope this finds you." },
	})
	bottle:setEx(shade.clear, shade.clear)
	if not shade.forceCompleteAndPay(user, quests.shadyBeach) then
		npc:sayOk(kRoom)
		return
	end
	npc:sayOk("(You floated the Glass Bottle out to sea. You feel a little better.)", { playerSpeaks = true })
end

-- eunwol_cavein, the collapsed way to Afrien: 38037 ends, Evan shows
function maple.caveIn(user: User)
	local stranded = user:quest(quests.evanCave)
	if not shade.isAdvanced(user) or stranded.state ~= shade.kStarted then
		user:message("The cave entrance has collapsed.")
		return
	end
	direction.talk(user, {
		{ player = true, text = "(The entrance has caved in. Afrien must be on the other side...)" },
		{ player = true, text = "(Wait... someone is standing over there.)" },
	})
	shade.forceCompleteAndPay(user, quests.evanCave)
end

-- 914050000_portal, the far end of the strait
function maple.boatArrive(user: User)
	local boat = user:quest(quests.boat)
	if not shade.isAdvanced(user) or boat.state == shade.kNotStarted then
		user:warp(fields.penguinPort)
	end
	if boat.state == shade.kStarted then
		boat:setEx(shade.clear, shade.clear)
		shade.forceCompleteAndPay(user, quests.boat)
	end
	user:warp(fields.straitIsland)
end

export type Atom = {
	type: number,
	x: number,
	y: number,
	speed: number,
	speedFactor: number,
	radius: number,
	damagePercent: number,
	delay: number,
	distance: number,
	angle: number,
}

function maple.snowWave(): { Atom }
	local rule = maple.snowball
	local atoms: { Atom } = {}
	for index = 1, rule.perWave do
		local kind = rule.kinds[math.random(#rule.kinds)]
		table.insert(atoms, {
			type = kind.type,
			x = math.random(rule.minX, rule.maxX),
			y = rule.skyY,
			speed = math.random(rule.minSpeed, rule.maxSpeed),
			speedFactor = rule.speedFactor,
			radius = kind.radius,
			damagePercent = rule.damagePercent,
			delay = (index - 1) * rule.stagger,
			distance = rule.floorY - rule.skyY,
			angle = rule.straightDown,
		})
	end
	return atoms
end

-- The round was survived: 38048's record, its end and the pay
function maple.finishSnowballs(user: User): boolean
	local snow = user:quest(quests.snowballs)
	if not shade.isAdvanced(user) or snow.state ~= shade.kStarted or user.hp <= 0 then
		return false
	end
	snow:setRecord(shade.clear)
	return shade.forceCompleteAndPay(user, quests.snowballs)
end

-- eunwol_914050001, the Big Penguin of the strait island
function maple.bigPenguin(npc: Npc, user: User)
	if not shade.isAdvanced(user) or user:questState(quests.boat) ~= shade.kCompleted then
		npc:sayOk("Squawk! What are you looking at?")
		return
	end
	local snow = user:quest(quests.snowballs)
	if snow.state == shade.kNotStarted then
		maple.lead(npc, {
			"Squawk! An intruder! An intruder on our island!",
			{ me = "Wait, I'm just looking for Aran. Have you seen her?" },
			"Aran? We don't know any Aran! Penguins, get the intruder! Snowballs, ready!",
		})
		if not snow:forceStart(npc.id) then
			npc:sayOk(kComeBack)
			return
		end
		user:createInstance(maple.event.snowball, fields.snowball)
	end
	if snow.state == shade.kStarted then
		if snow.record == shade.clear and shade.forceCompleteAndPay(user, quests.snowballs) then
			npc:sayNext("Squawk... You dodged every single one.")
		elseif npc:askYesNo("Squawk! Back for more? Dodge our snowballs for #b1 minute#k, intruder!") then
			user:createInstance(maple.event.snowball, fields.snowball)
		elseif npc:askYesNo("Then get off our island! Shall we send you back to #bRien#k?") then
			user:warp(fields.penguinPort)
		else
			return
		end
	end
	if user:questState(quests.reunionAran) ~= shade.kCompleted then
		maple.lead(npc, {
			"Squawk! You dodged our snowballs... You must be the kidnapper who's after our friend!",
			{ me = "Kidnapper? No, I'm just looking for Aran." },
		})
		npc:sayOk("Hmph. Then guess which igloo we're hiding in, and maybe we'll tell you where she is.")
		user:warp(fields.igloos)
	end
	if npc:askYesNo("Squawk. Do you want to go back to #bRien#k?") then
		user:warp(fields.penguinPort)
	end
end

local function iglooRound(value: number?): number?
	if value == nil then
		return nil
	end
	for round, values in iglooRounds do
		if values[1] == value or values[2] == value then
			return round
		end
	end
	return nil
end

local function hidePenguin(user: User, round: number)
	local values = iglooRounds[round]
	shade.setRecord(user, shade.record.penguin, tostring(values[math.random(#values)]))
end

-- map914050007: 38049 starts after the snowballs, round 1 hides a penguin
function maple.enterIgloos(user: User)
	if not shade.isAdvanced(user) then
		return
	end
	local igloos = user:quest(quests.igloos)
	if igloos.state == shade.kNotStarted then
		if user:questState(quests.snowballs) ~= shade.kCompleted or not igloos:forceStart() then
			return
		end
		igloos = user:quest(quests.igloos)
	end
	if igloos.state ~= shade.kStarted or igloos.record == shade.clear then
		return
	end
	if iglooRound(tonumber(shade.getRecord(user, shade.record.penguin))) == nil then
		hidePenguin(user, 1)
	end
	user:message("Find the igloo the penguin is hiding in, and click on it.")
end

-- eunwol_igloo1 .. 3: the right igloo moves the game on a round
function maple.igloo(npc: Npc, user: User, igloo: number)
	local igloos = user:quest(quests.igloos)
	if not shade.isAdvanced(user) or igloos.state ~= shade.kStarted or igloos.record == shade.clear then
		npc:sayOk("(A cozy igloo. Nobody seems to be inside.)", { playerSpeaks = true })
		return
	end
	local value = tonumber(shade.getRecord(user, shade.record.penguin))
	local round = iglooRound(value)
	if value == nil or round == nil then
		hidePenguin(user, 1)
		npc:sayOk("(Take a good look. Which igloo is the penguin hiding in?)", { playerSpeaks = true })
		return
	end
	if iglooOfPenguin[value] ~= igloo then
		npc:sayOk("Wrong igloo! Squawk squawk!")
		return
	end
	if round < #iglooRounds then
		hidePenguin(user, round + 1)
		npc:sayOk("Squawk! Lucky guess! But you won't find the next one so easily!")
		return
	end
	igloos:setRecord(shade.clear)
	shade.setRecord(user, shade.record.penguin, "")
	if not shade.forceCompleteAndPay(user, quests.igloos) then
		npc:sayOk(kRoom)
		return
	end
	npc:sayOk("Squawk... You found us every time. Fine, fine. Look, someone is coming this way!")
end

-- map915020001: the broken lock of the Orbis vault, then on to Ariant
function maple.orbisVault(user: User)
	local hideaway = user:quest(quests.phantomHideaway)
	if not shade.isAdvanced(user) or hideaway.state ~= shade.kStarted then
		return
	end
	direction.talk(user, {
		{ player = true, text = "(This is Phantom's Secret Storage Room... but the lock has been broken off.)" },
		{ player = true, text = "(Nobody's here. Maybe he came by recently. He has another storage room in #bAriant#k. I'll check there.)" },
	})
	hideaway:setRecord(shade.clear)
	if not shade.forceCompleteAndPay(user, quests.phantomHideaway) then
		return
	end
	local ariant = user:quest(quests.ariantVault)
	if ariant.state == shade.kNotStarted then
		ariant:forceStart()
	end
	user:warp(fields.ariantVault)
end

-- A base copy of a vault field moves a lone Shade into the vault instance
function maple.enterVault(user: User, fieldId: number): boolean
	if user.instanceId ~= maple.kSharedInstance or maple.vaultField(user) == nil then
		return false
	end
	return user:createInstance(maple.event.vaults, fieldId)
end

-- euwol_Phantom, Ariant's Treasure Chest: empty, but for a picture of Aria
function maple.ariantChest(npc: Npc, user: User)
	local ariant = user:quest(quests.ariantVault)
	if not shade.isAdvanced(user) or ariant.state ~= shade.kStarted then
		npc:sayOk("(The chest is empty.)", { playerSpeaks = true })
		return
	end
	maple.lead(npc, {
		{ me = "(Empty... He must have come and gone already.)" },
		{ me = "(There's a picture in a frame at the bottom. Aria... He still keeps it.)" },
		{ me = "(Phantom's last storage room is in #bLeafre#k. He has to be there.)" },
	})
	ariant:setRecord(shade.clear)
	if not shade.forceCompleteAndPay(user, quests.ariantVault) then
		npc:sayOk(kRoom)
		return
	end
	local leafre = user:quest(quests.leafreVault)
	if leafre.state == shade.kNotStarted then
		leafre:forceStart()
	end
	user:warp(fields.leafreVault)
end

-- map915020201: 38054 starts and Phantom attacks, spawned once per copy
function maple.phantomRoom(user: User, field: Field)
	if not shade.isAdvanced(user) or user:questState(quests.leafreVault) ~= shade.kCompleted then
		return
	end
	local fight = user:quest(quests.phantomFight)
	if fight.state == shade.kCompleted then
		return
	end
	if user.instanceId == maple.kSharedInstance then
		user:createInstance(maple.event.vaults, fields.leafreRoom)
	end
	if fight.state == shade.kNotStarted then
		if not fight:forceStart() then
			return
		end
		fight = user:quest(quests.phantomFight)
	end
	if fight.state ~= shade.kStarted or fight:canComplete() or field:mobCount(shade.mob.masterThiefPhantom) > 0 then
		return
	end
	field:spawnMobs(shade.mob.masterThiefPhantom, maple.vault.phantomX, maple.vault.phantomY)
	direction.talk(user, {
		{ speaker = npcs.phantom, text = "Who's there?! How dare you break into my storage room!" },
		{ player = true, text = "Phantom! Wait, it's me! I only broke the lock because..." },
		{ speaker = npcs.phantom, text = "And you laid your filthy hands on that picture, too. You'll pay for this, thief!" },
	})
end

-- map915020202: the walk to node 0, where q38055_start plays
function maple.phantomAfterFight(user: User)
	if not shade.isAdvanced(user) or user:questState(quests.phantomFight) ~= shade.kCompleted then
		return
	end
	if user:questState(quests.phantom) ~= shade.kNotStarted then
		return
	end
	if user.instanceId == maple.kSharedInstance then
		user:createInstance(maple.event.vaults, fields.phantomRoom)
	end
	direction.begin(user, { lock = false })
	direction.walkTo(user, "left")
end

-- q38055_start, node 0 of 915020202: Phantom treats the Shade as a stranger
function maple.harshJoke(user: User)
	user:forcedInput("none")
	local joke = user:quest(quests.phantom)
	if shade.isAdvanced(user) and joke.state == shade.kNotStarted then
		direction.talk(user, {
			{ speaker = npcs.phantom, text = "Ugh... Fine, you win. Now tell me who you are, and how you knew about this place." },
			{ player = true, text = "Phantom, quit joking around. It's me! We fought the Black Mage together. And Aria..." },
			{ speaker = npcs.phantom, text = "Don't you dare say her name. I've never seen you before in my life, and I don't take kindly to strangers who talk about Aria." },
		})
		joke:forceStart(npcs.phantom)
	end
	direction.finish(user)
end

-- A base copy of a Lupin forest field moves a lone Shade into the instance
function maple.enterLupinForest(user: User, fieldId: number): boolean
	local reunion = user:quest(quests.luminousReunion)
	if not shade.isAdvanced(user) or reunion.state ~= shade.kStarted or reunion.record == maple.lupinsClear then
		return false
	end
	if user.instanceId == maple.kSharedInstance then
		return user:createInstance(maple.event.lupin, fieldId)
	end
	return true
end

-- map910141100: Lania leads the way into the forest
function maple.forestEdge(user: User)
	if not maple.enterLupinForest(user, fields.forestEdge) then
		return
	end
	user:speaker(npcs.laniaHome):sayOk("This is the edge of the forest. Our house is just past here. Stay close, okay? The Lupins have been acting up lately.")
	user:warp(fields.forest)
end

-- map910141101: the Lupins block the path, spawned by the instance
function maple.lupinForest(user: User)
	if maple.enterLupinForest(user, fields.forest) then
		user:message("Defeat all the Lupins blocking the way to Lania's home.")
	end
end

-- map910141110: the walk to node 0, where map910141110_direction plays
function maple.laniaHome(user: User)
	if not maple.enterLupinForest(user, fields.laniaHome) then
		return
	end
	direction.begin(user, { lock = false })
	direction.walkTo(user, "left")
end

-- map910141110_direction, node 0: Luminous does not know the Shade
function maple.luminousMeeting(user: User)
	user:forcedInput("none")
	local reunion = user:quest(quests.luminousReunion)
	if shade.isAdvanced(user) and reunion.state == shade.kStarted and user.instanceId ~= maple.kSharedInstance then
		direction.talk(user, {
			{ speaker = npcs.laniaHome, text = "Luminous, I'm home! I brought someone who says he's your friend." },
			{ player = true, text = "Luminous! It's really you. Do you remember me? We fought the Black Mage together!" },
			{ speaker = npcs.luminous, text = "...Lania, get behind me. I don't know who you are, but I've never seen you before." },
			{ player = true, text = "(Not him too... He looks at me like a stranger. Just like Phantom did.)" },
			{ speaker = npcs.luminous, text = "If you came here to cause trouble, you'll regret it. Leave." },
		})
		reunion:setRecord(maple.lupinsClear)
	end
	direction.finish(user)
end

return maple
