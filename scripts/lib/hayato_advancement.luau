--!strict
-- The Hayato 3rd and 4th job, the gear quests, the 125-161 story 57144-57161 and the optional quests
local kannaJob = require("lib/kanna_advancement")
local sengoku = require("lib/sengoku")
local templeOfTime = require("lib/temple_of_time")

local hayatoAdvancement = {}

local kNotStarted = sengoku.kNotStarted
local kCompleted = sengoku.kCompleted

hayatoAdvancement.job = {
	hayato2 = sengoku.job.hayato2,
	hayato3 = sengoku.job.hayato3,
	hayato4 = sengoku.job.hayato4,
}

-- Quest.wz lvmin of the 3rd and 4th job advancements
hayatoAdvancement.level = {
	thirdJob = 60,
	fourthJob = 100,
}

hayatoAdvancement.quest = {
	learningGale = 57000,
	movinOnMuLung = 57144,
	muLungsContribution = 57145,
	taeSooAndYou = 57146,
	forestHappenings = 57147,
	muLungMojo = 57148,
	shadowOfChaos = 57149,
	chaosRising = 57150,
	unexpectedMessage = 57151,
	unexpectedMessenger = 57152,
	fourthKing = 57153,
	questionableAllegiance = 57154,
	noLove = 57155,
	allianceAssemble = 57156,
	sengokuShowdown = 57157,
	demonsLair1 = 57158,
	demonsLair2 = 57159,
	demonsLair3 = 57160,
	endOfAnEra = 57161,
	thirdJob = 57163,
	fourthJob = 57164,
	giftFromShingen = 57165,
	godAmongHorses = 57166,
	mistCutter = 57167,
	motonariTheMagnanimous = 57168,
	lostMemoriesFound = 57172,
	sakunoBeckons = 57475,
	stopRanmaru = 57476,
}

hayatoAdvancement.npc = {
	takeda = sengoku.npc.takeda,
	mouri = sengoku.npc.mouri,
	haruaki = sengoku.npc.haruaki,
	sakuno = sengoku.npc.sakuno,
	hideyoshi = 9130025,
	tadakatsu = 9130027,
	kikkawa = 9130029,
	takedaAtTheGates = 9130076,
	takigawa = 9130078,
	tokugawa = 9130087,
	doGong = 2091001,
	taeSang = 2091002,
	taeSoo = 2091003,
}

hayatoAdvancement.item = {
	excellentHarness = 4033277,
}

-- Keen Edge, Hayato's Link Skill, granted with the 4001 skills
hayatoAdvancement.skill = {
	keenEdge = 40010001,
}

local quest = hayatoAdvancement.quest
local npcId = hayatoAdvancement.npc
local field = kannaJob.field
local event = kannaJob.event
local mob = kannaJob.mob
local spot = kannaJob.spawnSpot

-- 807050503 carries Map.wz fieldScript JPHayato: Hayato's Takigawa fight, where Kanna's is 807050504
local hayatoTemple = field.hayatoTemple

type Dialog = { noEsc: boolean?, playerSpeaks: boolean?, flip: boolean?, boxChat: boolean?, color: number? }

local player: Dialog = { playerSpeaks = true }

local sayPages = kannaJob.sayPages
local offer = kannaJob.offer
local finish = kannaJob.finish
local startAndComplete = kannaJob.startAndComplete
local runSteps = kannaJob.runSteps

local function isStarted(user: User, questId: number): boolean
	return kannaJob.isStarted(user, questId)
end

local function isCompleted(user: User, questId: number): boolean
	return kannaJob.isCompleted(user, questId)
end

local function isHunting(user: User, questId: number): boolean
	return kannaJob.isHunting(user, questId)
end

-- The quest started and completed, then the job. The advancements carry no medal or item
local function advance(npc: Npc, user: User, advancement: Quest, nextJob: number): boolean
	if advancement.state == kNotStarted and not advancement:forceStart(npc.id) then
		npc:sayOk("(My Battoujutsu isn't ready for this yet.)", player)
		return false
	end
	if advancement.state ~= kCompleted and not advancement:forceComplete(npc.id) then
		npc:sayOk("(My Battoujutsu isn't ready for this yet.)", player)
		return false
	end
	if not user:setJob(nextJob) then
		log(`[Hayato] character {user.id} could not become job {nextJob}`)
		return false
	end
	return true
end

-- q57163s and Takeda's resume: job 4111
function hayatoAdvancement.thirdJob(npc: Npc, user: User, advancement: Quest)
	if user.job ~= hayatoAdvancement.job.hayato2 or user.level < hayatoAdvancement.level.thirdJob then
		npc:sayOk("(My Battoujutsu isn't ready for this yet.)", player)
		return
	end
	sayPages(npc, {
		"(My blade is quicker than it was. The Shimada style is coming back to me, one cut at a time.)",
		"(The katana no longer feels like a stranger in my hand. I can draw and strike in a single breath again.)",
	}, player)
	if not advance(npc, user, advancement, hayatoAdvancement.job.hayato3) then
		return
	end
	npc:sayOk("(One day, the falcon will take flight once again. That day is closer now.)", player)
end

-- q57164s and Takeda's resume: job 4112
function hayatoAdvancement.fourthJob(npc: Npc, user: User, advancement: Quest)
	if user.job ~= hayatoAdvancement.job.hayato3 or user.level < hayatoAdvancement.level.fourthJob then
		npc:sayOk("(My Battoujutsu isn't ready for this yet.)", player)
		return
	end
	sayPages(npc, {
		"(Every technique I lost when I fell into this world... I remember them all now.)",
		"(No, I am stronger than I was in Japan. Maple World has sharpened my blade.)",
	}, player)
	if not advance(npc, user, advancement, hayatoAdvancement.job.hayato4) then
		return
	end
	npc:sayOk("(The Bladed Falcon has returned. Nobunaga, your days are numbered. I should tell the princess.)", player)
end

-- The advancement an autoAccept start left unfinished (End Chat, a failed job change), offered again
local function resumeAdvancement(npc: Npc, user: User): boolean
	if user.job == hayatoAdvancement.job.hayato2 and user.level >= hayatoAdvancement.level.thirdJob then
		hayatoAdvancement.thirdJob(npc, user, user:quest(quest.thirdJob))
		return true
	end
	if user.job == hayatoAdvancement.job.hayato3 and user.level >= hayatoAdvancement.level.fourthJob then
		hayatoAdvancement.fourthJob(npc, user, user:quest(quest.fourthJob))
		return true
	end
	return false
end

-- q57144s: Sakuno's letter sends the user to Tae Sang in Mu Lung
function hayatoAdvancement.offerMovinOnMuLung(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Hayato, a merchant from #m250000000# brought troubling news. Soldiers bearing the Oda crest have been seen near the Peach Farm.",
		"If Nobunaga has set his sights on Mu Lung, we cannot ignore it. Please find #b#p2091002##k in Mu Lung and learn what he has seen. - Sakuno",
	}, "Will you go to Mu Lung for me?", "#p2091002# lives in #m250000001#. Please be careful, Hayato.", "Please reconsider. I have no one else I can send.")
end

local function finishMovinOnMuLung(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "I don't recognize your markings. What brings you to Mu Lung?" })
end

local function offerMuLungsContribution(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"A suspicious group of people wearing odd clothing passed through when I was on my way to the Peach Farm. They sort of looked like you actually, frilly and ancient.",
		"I didn't pay much attention. I was inspecting the trees. The blossoms are particularly vibrant this time of year. Talk to Tae Soo. He's the farmer around here.",
	}, "Will you look for Tae Soo?", "Exit Mu Lung and head west to get to the Peach Farm. Tae Soo looks after the farm, so he should be easy to find. And be sure to marvel at the trees!", "I see. Well, it looks like you're on your own.")
end

local function finishMuLungsContribution(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "What a healthy tree! This year's harvest should be excellent. Oh! hello. You were looking for me?" })
end

local function offerTaeSooAndYou(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Suspicious people? Yes, I did see them. It was right around the time Tae Sang came to inspect the trees.",
		"The Peach Monkeys and Reindeer were in a tizzy when that group passed through. I've never seen them so worked up. I fear they're becoming a threat to the farm.",
	}, "If they don't settle down, this year's harvest will be ruined. They must learn discipline! Can you teach them?", "Give them a good wallop! I want to see some monkey fur on you when you return.", "I guess you're making the right decision. These majestic trees DO deserve to die at the hands of a feral monkey colony, don't they?")
end

local function finishTaeSooAndYou(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"How's the Peach Monkey and Reindeer situation?",
		"That was brilliant. They're as docile as can be now. This year will bring a magnificent harvest after all.",
	}, "What motivation do your enemies have for ruining my precious peaches? There must be something for them to gain.")
end

local function offerForestHappenings(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Perhaps they were just envious of the peachy aroma wafting through the air. Not everyone can whip up a killer harvest like this, you know.",
	}, "Why not ask Do Gong in Mu Lung Temple? He keeps an eye on everything in Mu Lung.", "Mu Lung Temple is to the right of Mu Lung. Do Gong is the wisest of the masters. I'd be surprised if he doesn't have something worthwhile to say.", "You're better off asking Do Gong for more info. I'm just a simple peach man.")
end

local function finishForestHappenings(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "No need to speak. I already know what you seek." })
end

local function offerMuLungMojo(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"You don't know this, but Maple World's energy flows strongest in Mu Lung. You could say Mu Lung is the piece that holds the whole puzzle together. When evil is afoot in Mu Lung, you can be sure that Maple World's energy is the goal.",
	}, "The people you speak of are after Mu Lung's energy, no doubt. If they were near the Peach Farm, they will soon be upon the forest, where the energy flows strongest. You must follow them.", "There's a forest deep within the farm; a forest teeming with monsters warped by Mu Lung's energy. The Sage Cats are particularly nasty, but I would like you to hunt them.", "Success rarely follows apathy.")
end

local function finishMuLungMojo(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "Did you find what you were looking for?" }, "So they planned to use Mu Lung's energy to control the monsters. But why?")
end

local function offerShadowOfChaos(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"They must be headed for the Goblin Forest. It's a real energy sinkhole.",
	}, "Investigate the Goblin Forest to discover the true intentions of these menaces. I can assure you they're up to no good.", "The goblins have dug in deep within the Virtuous Forest. The lord of the area is powerful, so you would do well to prepare yourself and move with caution.", "Success rarely follows apathy.")
end

-- Shadow of Chaos (57149) is selfComplete: Do Gong also takes the report
local function finishShadowOfChaos(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"How could Akechi Mitsuhide have orchestrated this invasion? That silver-haired devil could be more of a threat than Nobunaga...",
	}, "I must send word to Momijigaoka.")
end

-- Chaos Rising (57150) is selfComplete: Sakuno's letter and the user's resolve in one talk
local function chaosRising(npc: Npc, _user: User, q: Quest)
	sayPages(npc, {
		"Dear loyal subject, I received your report. You have uncovered a plot none could predict. Akechi Mitsuhide is a traitor to us all, even Nobunaga.",
		"However, it matters little whether Mitsuhide works of his own accord. Both he and Nobunaga must be stopped.",
		"Do not let this new development faze your resolve. You must keep your focus to unravel the enemy's plan.",
		"Haruaki and I will deal with the confusion in Momijigaoka. You focus on saving the world. - Sakuno",
	})
	if not startAndComplete(npc, q) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	sayPages(npc, {
		"The princess is right. It doesn't matter who I face. All evil must be banished from Maple World.",
		"I won't let the problems of my people infect Maple World. I have no choice but to take down anyone who gets in my way...",
		"I will restore the Matsuyama clan if I must tear down the pillars of the sky to do so.",
	}, player)
	npc:sayOk("But where do I start?", player)
end

-- q57151s: Sakuno's letter calls the user back to Momijigaoka
function hayatoAdvancement.offerUnexpectedMessage(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Hayato, please return to Momijigaoka as soon as you can. Something has happened that I cannot put in a letter. - Sakuno",
	}, "Will you return to Momijigaoka?", "I will be waiting in #m807000000#.", "Please hurry, Hayato. It is urgent.")
end

local function finishUnexpectedMessage(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "Welcome back. We can talk when you've had a chance to get your bearings." })
end

-- q57152s: the letter from Hideyoshi
function hayatoAdvancement.offerUnexpectedMessenger(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"A messenger arrived from the Oda Army this morning. He carried a letter from #bHashiba Hideyoshi#k, one of Nobunaga's Four Heavenly Kings.",
		"Hideyoshi asks for a secret meeting outside the eastern walls of Honnou-ji. He says he has something to tell us that Nobunaga must never hear.",
		"It may be a trap... but if it isn't, we cannot afford to ignore it. The generals are discussing it right now.",
	}, "Will you help us decide what to do?", nil, "I understand. Please come back when you are ready.")
end

-- q57152e: the generals cannot agree
function hayatoAdvancement.finishUnexpectedMessenger(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"Shingen wants to storm the walls, Kenshin says it is a trap, and Motonari will not say anything at all...",
		"The generals have argued all day. Perhaps #b#p9130010##k could settle this. They listen to him.",
	})
end

-- q57153s: Haruaki settles the argument and sends the user to the eastern wall
function hayatoAdvancement.offerFourthKing(npc: Npc, user: User, q: Quest)
	sayPages(npc, {
		"The generals will argue until Nobunaga dies of old age. I've made the decision for them: you will meet Hideyoshi.",
		"If it is a trap, you are the only one who can cut your way out of it. If it isn't, you are the only one Hideyoshi will trust. Either way, it has to be you.",
	})
	if not npc:askAccept("I can send you to the eastern Honnou-ji wall with my magic. Are you ready?") then
		npc:sayOk("Don't keep a King of Heaven waiting too long.")
		return
	end
	if q.state == kNotStarted and not q:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	user:createInstance(event.easternWall, field.easternWall)
end

-- q57153e: Hideyoshi was waiting
function hayatoAdvancement.finishFourthKing(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"So the princess sent the Bladed Falcon. Good. I am #bHashiba Hideyoshi#k, and this is #bTokugawa Ieyasu#k.",
		"We did not come here to fight you. Hear me out before you draw that blade.",
	})
end

-- The Oda Pursuers of Questionable Allegiance (57154), only in the user's own copy of the eastern wall
local function spawnPursuers(user: User)
	if user.instanceId == sengoku.kSharedInstance or not isHunting(user, quest.questionableAllegiance) then
		return
	end
	local here = user.field
	if here.id ~= field.easternWall or here:mobCount(mob.odaPursuer) > 0 then
		return
	end
	for _, x in spot.pursuerXs do
		here:spawnMobs(mob.odaPursuer, x, spot.pursuerY)
	end
	user:progressMessage("Nobunaga's pursuers have found you! Defeat them.")
end

-- q57154s: the meeting is cut short by Nobunaga's pursuers
function hayatoAdvancement.offerQuestionableAllegiance(npc: Npc, user: User, q: Quest)
	sayPages(npc, {
		"Nobunaga is no longer the man we swore to follow. Ieyasu and I wish to leave his ranks and join your alliance.",
		"Wait... Did you hear that? Those are Oda footsteps. We were followed!",
	})
	if not npc:askAccept("Deal with them, Hayato! Then speak with #b#p9130027##k.") then
		npc:sayOk("There's no time to think about it!")
		return
	end
	if q.state == kNotStarted and not q:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	spawnPursuers(user)
end

local function finishQuestionableAllegiance(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "Wait!" }, "Nobody else seems to be following us.")
end

-- q57155s: the commanders go back to Momijigaoka
function hayatoAdvancement.offerNoLove(npc: Npc, user: User, q: Quest)
	sayPages(npc, {
		"More of them will come. This place is no longer safe for Lord Hideyoshi and Lord Ieyasu.",
		"Take them back to Momijigaoka. I'll hold off whatever Nobunaga sends after us.",
	})
	if not npc:askAccept("Will you escort them to Momijigaoka?") then
		npc:sayOk("Hurry. I can't hold them forever.")
		return
	end
	if q.state == kNotStarted and not q:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	user:warp(field.momijigaoka)
end

-- q57155e: Hideyoshi and Ieyasu join the alliance
function hayatoAdvancement.finishNoLove(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"Hideyoshi and Ieyasu have pledged themselves to our alliance. With two of the Four Heavenly Kings on our side, Nobunaga has lost half of his strength.",
		"You did wonderfully, Hayato. The final battle is close now. Rest while you can.",
	})
end

-- q57156s: Shingen calls the alliance together
function hayatoAdvancement.offerAllianceAssemble(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Hayato, #b#p9130000##k is calling every member of the alliance back to Momijigaoka. I believe the time has come. - Sakuno",
	}, "Will you return to Momijigaoka and speak with Shingen?", "Shingen is waiting in #m807000000#.", "Please hurry. Everyone is gathering.")
end

local function finishAllianceAssemble(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "Everyone is finally here. Let's get started." })
end

-- q57157s: the speech, then the march to the Southern Gates
function hayatoAdvancement.offerSengokuShowdown(npc: Npc, user: User, q: Quest)
	sayPages(npc, {
		"Warriors of the alliance! Nobunaga's Four Heavenly Kings are broken. Two of them stand with us today!",
		"The chance to crush Nobunaga once and for all is here! We march on Honnou-ji!",
	})
	if not npc:askAccept("Hayato, will you march with us to the Southern Gates of Honnou-ji?") then
		npc:sayOk("Gather yourself, then. My hair can wait, but Nobunaga will not.")
		return
	end
	if q.state == kNotStarted and not q:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	user:warp(field.southernGates)
end

local function finishSengokuShowdown(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "Hayato, I've got a job for you." })
end

local barbers = "What happened, did somebody cut off your power? I knew I couldn't trust those camp barbers..."

local function offerDemonsLair1(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"You've been a real help to our alliance, the kind of soldier I dream about when I'm taking my mighty-naps. That's why I planned this whole thing around you.",
	}, "I'm sending you in first. You're going to go in to the temple, stir up a little chaos, and help my boys get inside without too much of a struggle. It's going to be dangerous, even for the Bladed Falcon, but I think you can pull it off. You in?", "Excellent! I might as well spread tidings of victory right now! Best of luck to you. Charge through the Honnou-ji main gates and go wild!", barbers)
end

local function finishDemonsLair1(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "How fares the battle?" }, "You did all right out there. I saw those yellow-bellied Oda dogs flying over the hillside to get away from you.")
end

local function offerDemonsLair2(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {}, "The real fight starts here. I'm sending in my best men to begin the assault, and I want you alongside them. Ready for some action?", "Fight your way deeper into the battlefield and take care of the samurai captains. I can't wait to watch them scrambling around without their bosses. Could you take care of 300 Oda Samurai Captains? It's the only way to win a battle.", barbers)
end

local function finishDemonsLair2(npc: Npc, _user: User, q: Quest)
	finish(npc, q, { "How fares the battle?" }, "See that? The enemies are scattering! Their base is crumbling! I can feel the winds of victory ruffling my mustache. Today is the day I feel like a king!")
end

local function offerDemonsLair3(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"There's only one thing left to do. Defeat Takigawa Kazumasu and reclaim Honnou-ji. The enemy resistance should fall apart without Kazumasu.",
	}, "You should have no problem with Kazumasu, right?", "Kazumasu is hiding in Honnou-ji Temple. He knows the end is coming. Don't let him down!", barbers)
end

-- q57160e and Takigawa (9130078) in the temple's aftermath: the end of The Demon's Lair 3, then back to the gates
function hayatoAdvancement.finishDemonsLair3(npc: Npc, user: User, q: Quest)
	if q.state == sengoku.kStarted and q:canComplete(npc.id) then
		sayPages(npc, {
			"Ugh... So this is how it ends. Cut down by a single draw of the blade...",
			"Laugh while you can, samurai. Lord Nobunaga is already gone from Honnou-ji. You've won a temple, nothing more...",
		})
		if not q:complete(npc.id) then
			npc:sayOk("(I should make room in my inventory first.)", player)
			return
		end
		npc:sayNext("(Kazumasu is gone. Honnou-ji is ours again... but where has Nobunaga fled?)", player)
	end
	user:warp(field.southernGates, kannaJob.portal.southernGatesIn00)
end

-- q57161s: Haruaki looks ahead, and the quest ends at once (autoPreComplete)
function hayatoAdvancement.endOfAnEra(npc: Npc, _user: User, q: Quest)
	sayPages(npc, {
		"Honnou-ji is ours again, and Nobunaga has fled. The war is over... for now.",
		"Wherever Nobunaga is, he will not be resting. Keep your blade sharp, Hayato, and prepare for the day you face him again.",
	})
	if not startAndComplete(npc, q) then
		npc:sayOk("Let's talk about this later.")
		return
	end
	npc:sayOk("The era of war is over, but the era of peace will need its guardians... The Bladed Falcon among them, I hope.")
end

-- Motonari the Magnanimous (57168) has no script: its start act gives the 3rd job gear and medal, and it ends at once
local function motonariTheMagnanimous(npc: Npc, _user: User, q: Quest)
	sayPages(npc, {
		"You've grown very strong in this new world, Hayato. I am pleased to see my faith in you was well-placed.",
		"Your equipment is ready. The blacksmiths have been working around the clock. I hope you will treasure them, as we treasure your service.",
	})
	if not startAndComplete(npc, q) then
		npc:sayOk("Make room in your Equip inventory first. The smiths made a full set.")
		return
	end
	npc:sayOk("Wear them with pride.")
end

-- Mist Cutter (57167) has no script: its start act gives the 4th job gear and medal, and it ends at once
local function mistCutter(npc: Npc, _user: User, q: Quest)
	sayPages(npc, {
		"Hayato, a scout found the pieces of a blade in the forest. I believe it was yours, so I took the liberty of having it reforged. I have also had your original armor recreated.",
		"You have been of great service to my reign. It is only fitting to return you to your former status. Please cherish these gifts.",
	})
	if not startAndComplete(npc, q) then
		npc:sayOk("You carry too much already. Please relieve yourself of some items.")
		return
	end
	npc:sayOk("May the Mist Cutter serve you as well as it once did.")
end

-- q57172s: Mouri sees the user's growth, which brings back the Memory Keeper's memory
function hayatoAdvancement.lostMemoriesFound(npc: Npc, user: User, q: Quest)
	sayPages(npc, {
		"I've been watching you fight for Maple World, Hayato. Your dedication is impressive.",
		"I, Mouri Motonari, hope that you will call me an ally. The two of us have a great future together.",
	})
	if not startAndComplete(npc, q) then
		npc:sayOk("Let's talk about this later.")
		return
	end
	templeOfTime.restoreMemory(user)
	npc:sayOk(`Continue your quest, and I shall ensure we go down in history. Your memories should be yours again: return to the #p{kannaJob.npc.memoryKeeper}#.`)
end

local function offerGiftFromShingen(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Hey Hayato, you're looking tough as a wild boar. I've got to tell you, I've been impressed with the gumption you've got. You're a real stand-up kind of samurai.",
		"I just, aw geez do I hate this kind of mushy nonsense. Look, I got you something. Don't get all emotional on me and start expecting 'handshakes' or 'pleasantries'. It's just because you did a good job. Only, it's not exactly done.",
	}, "I need to find the right harness for the job, and frankly I don't feel comfortable asking another warrior for their clothing sizes. Are you up for a little shopping?", "No samurai ever turns down presents. It's the first line in the bushido code book... I think. Go talk to #b#p9130029##k and see if you can get fitted for a nice harness.", "I promise it's a great gift, it's just not a complete great gift.")
end

-- The act takes the harness and teaches Great Horse Onikageh
local function finishGiftFromShingen(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"Did you find a worthy harness?",
		"Wow, that is one fine harness you got! Those red details would really light up my mane... maybe I'll go get one for myself later.",
		"Oh, I'm forgetting myself. I, lord of all that is mighty and strong, present you with the Onikageh, the greatest horse in all of the Takeda Cavalry. It is a symbol of our proud heritage.",
	}, "You've treated us like family. You've fought for us, you've bled for us, now you will ride like us. May Onikageh serve you well.")
end

-- q57166s: Sakuno's letter calls the user home
function hayatoAdvancement.offerGodAmongHorses(npc: Npc, _user: User, q: Quest)
	npc:sayNext("Hayato, I have something to tell you. Please come to Momijigaoka.")
	npc:sayNextPrev("(I wonder what's going on... Maybe the Oda Army is on the move? I need to return to Momijigaoka quickly.)", player)
	if q.state == kNotStarted and not q:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
	end
end

-- The act teaches Sacred Horse Onikageh and Echo of Hero and gives the Razor Gale medal
local function finishGodAmongHorses(npc: Npc, _user: User, q: Quest)
	sayPages(npc, {
		"Your battoujutsu is stronger than ever. I hope you'll still be at our side when the days of battle come again.",
		"I've got something for your hard work.",
	})
	if not q:complete(npc.id) then
		npc:sayOk("Please make room in your Equip inventory first, Hayato.")
		return
	end
	npc:sayNext("My father once used this harness. If Shingen-Daimyo has provided you with Onikageh, this harness is the only equipment suitable for such a noble steed.")
	npc:sayOk("May the glory of the Matsuyama clan live once more.")
end

-- At Sakuno herself the letter is not needed: 57166 starts and ends in one talk
local function godAmongHorsesAtSakuno(npc: Npc, user: User, q: Quest)
	if q.state == kNotStarted and not q:start(npc.id) then
		npc:sayOk("This is not the time for that yet.")
		return
	end
	finishGodAmongHorses(npc, user, q)
end

-- q57475s: Tokugawa has found Mori Ranmaru
function hayatoAdvancement.offerSakunoBeckons(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"Hello, Hayato.",
		"#b#p9130087##k thinks he knows what #b#p9130090##k, the Oda Army's head Onmyouji, is up to. He is waiting at #b#m211041700##k in the El Nath Mountains.",
	}, "Will you meet him there?", "Go to #b#m211041700##k in the El Nath Mountains and report to #b#p9130087##k to learn the details.", "Please think about it. Ranmaru is dangerous.")
end

local function finishSakunoBeckons(npc: Npc, _user: User, q: Quest)
	finish(npc, q, {
		"Hello, Hayato. #b#p9130090##k has been hiding here, in the mines below El Nath.",
	})
end

-- q57476s: Ranmaru's secret altar. The quest has no end demand and stays started
function hayatoAdvancement.offerStopRanmaru(npc: Npc, _user: User, q: Quest)
	offer(npc, q, {
		"#b#p9130090##k has built a secret altar deep in #m211041700#. I do not know what ritual he is preparing, but it cannot be anything good.",
	}, "It's time someone taught #b#p9130090##k a lesson. Will you go?", "The way to his altar is through #m211041700#. Be careful.", "Think it over. I will wait here.")
end

-- q57000s: Hayato's Link Skill, learned with the class, so the quest only shows the notice
function hayatoAdvancement.learningGale(npc: Npc, _user: User, q: Quest)
	if not startAndComplete(npc, q) then
		return
	end
	npc:sayOk(`#b#q{hayatoAdvancement.skill.keenEdge}##k is Hayato's Link Skill. You learned it with your path, so there is nothing more to do.`)
end

-- Where a Hayato on the 125-150 story enters Honnou-ji: the eastern wall (57153 / 57154) or the Southern Gates (57157-57160). Nil when neither
function hayatoAdvancement.honnoujiTarget(user: User): number?
	if not sengoku.isHayato(user.job) then
		return nil
	end
	if isStarted(user, quest.fourthKing)
		or (isCompleted(user, quest.fourthKing) and user:questState(quest.noLove) == kNotStarted) then
		return field.easternWall
	end
	if isStarted(user, quest.sengokuShowdown)
		or (isCompleted(user, quest.sengokuShowdown) and not isCompleted(user, quest.demonsLair3)) then
		return field.southernGates
	end
	return nil
end

-- Sends a Hayato on the 125-150 story back into Honnou-ji (after a relog or a walk out). Ends the script when it moves the user
function hayatoAdvancement.enterHonnouji(user: User)
	local target = hayatoAdvancement.honnoujiTarget(user)
	if target == field.easternWall then
		user:createInstance(event.easternWall, field.easternWall)
	elseif target == field.southernGates then
		user:warp(field.southernGates)
	end
end

-- enterHonnouji (807020100 north00) during the 125-150 story: true once it moved the user
function hayatoAdvancement.enterHonnoujiPortal(user: User, _portal: Portal): boolean
	if hayatoAdvancement.honnoujiTarget(user) == nil then
		return false
	end
	hayatoAdvancement.enterHonnouji(user)
	return true
end

local function offerHonnouji(npc: Npc, user: User): boolean
	local target = hayatoAdvancement.honnoujiTarget(user)
	if target == nil then
		return false
	end
	if target == field.easternWall then
		npc:sayNext("Hideyoshi is waiting for you outside the eastern walls of Honnou-ji. Don't keep a King of Heaven waiting.")
	else
		npc:sayNext("The time to fight has come. My hair is standing on-end in anticipation! I need you at Honnou-ji.")
	end
	if not npc:askYesNo("Shall I have my men take you there now?") then
		npc:sayOk("Head north from Momijigahara 2 when you are ready.")
		return true
	end
	hayatoAdvancement.enterHonnouji(user)
	return true
end

-- Takeda Shingen (9130000), Momijigaoka: a resumed advancement, 57156, 57157, 57165 and the way back into Honnou-ji
local function takeda(npc: Npc, user: User): boolean
	if resumeAdvancement(npc, user) then
		return true
	end
	if runSteps(npc, user, {
		{ quest = quest.allianceAssemble, finish = finishAllianceAssemble },
		{ quest = quest.sengokuShowdown, start = hayatoAdvancement.offerSengokuShowdown },
		{
			quest = quest.giftFromShingen,
			start = offerGiftFromShingen,
			finish = finishGiftFromShingen,
			waiting = "A rider must use the best quality items available. Otherwise, you put your life on the line. #b#p9130029##k should have a harness for you.",
		},
	}) then
		return true
	end
	return offerHonnouji(npc, user)
end

-- Princess Sakuno (9130021), Momijigaoka: every step of this line she starts or ends
local function sakuno(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.mistCutter, start = mistCutter, finish = mistCutter },
		{ quest = quest.movinOnMuLung, start = hayatoAdvancement.offerMovinOnMuLung, waiting = "Go to Mu Lung and locate Tae Sang." },
		{ quest = quest.chaosRising, start = chaosRising, finish = chaosRising },
		{ quest = quest.unexpectedMessage, start = hayatoAdvancement.offerUnexpectedMessage, finish = finishUnexpectedMessage },
		{ quest = quest.unexpectedMessenger, start = hayatoAdvancement.offerUnexpectedMessenger, finish = hayatoAdvancement.finishUnexpectedMessenger },
		{ quest = quest.noLove, finish = hayatoAdvancement.finishNoLove },
		{ quest = quest.allianceAssemble, start = hayatoAdvancement.offerAllianceAssemble, waiting = "Shingen-Daimyo is summoning the alliance." },
		{ quest = quest.sakunoBeckons, start = hayatoAdvancement.offerSakunoBeckons, waiting = "Go to #b#m211041700##k in the El Nath Mountains and report to #b#p9130087##k to learn the details." },
		{ quest = quest.godAmongHorses, start = godAmongHorsesAtSakuno, finish = finishGodAmongHorses },
	})
end

-- Mouri Motonari (9130008), Momijigaoka: 57168 and 57172
local function mouri(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.motonariTheMagnanimous, start = motonariTheMagnanimous, finish = motonariTheMagnanimous },
		{ quest = quest.lostMemoriesFound, start = hayatoAdvancement.lostMemoriesFound, finish = hayatoAdvancement.lostMemoriesFound },
	})
end

-- Tsuchimikado Haruaki (9130010), Momijigaoka: 57153, the way back to the eastern wall, and 57161
local function haruaki(npc: Npc, user: User): boolean
	if hayatoAdvancement.honnoujiTarget(user) == field.easternWall then
		if npc:askYesNo("Rendezvous with Hashiba Hideyoshi outside the Eastern Honnou-ji wall. Shall I send you there again?") then
			user:createInstance(event.easternWall, field.easternWall)
		end
		return true
	end
	return runSteps(npc, user, {
		{ quest = quest.fourthKing, start = hayatoAdvancement.offerFourthKing },
		{ quest = quest.endOfAnEra, start = hayatoAdvancement.endOfAnEra, finish = hayatoAdvancement.endOfAnEra },
	})
end

-- Hashiba Hideyoshi (9130025), the eastern wall: 57153 and 57154, and the pursuers again after a relog
local function hideyoshi(npc: Npc, user: User): boolean
	if runSteps(npc, user, {
		{ quest = quest.fourthKing, finish = hayatoAdvancement.finishFourthKing },
		{ quest = quest.questionableAllegiance, start = hayatoAdvancement.offerQuestionableAllegiance },
	}) then
		return true
	end
	if not isStarted(user, quest.questionableAllegiance) then
		return false
	end
	if not isHunting(user, quest.questionableAllegiance) then
		npc:sayOk("You've dealt with them. Speak with #b#p9130027##k, he will know what to do next.")
		return true
	end
	npc:sayOk("There are still enemies everywhere.")
	spawnPursuers(user)
	return true
end

-- Honda Tadakatsu (9130027), the eastern wall: 57154 and 57155
local function tadakatsu(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.questionableAllegiance, finish = finishQuestionableAllegiance, waiting = "There are still enemies everywhere." },
		{ quest = quest.noLove, start = hayatoAdvancement.offerNoLove, waiting = "Take Lord Hideyoshi and Lord Ieyasu to Princess Sakuno in Momijigaoka." },
	})
end

-- Takeda Shingen (9130076), Southern Gates: 57157 to 57160
local function takedaAtTheGates(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.sengokuShowdown, finish = finishSengokuShowdown },
		{ quest = quest.demonsLair1, start = offerDemonsLair1, finish = finishDemonsLair1, waiting = "Defeat 200 of the Oda Army's low-ranking warriors and secure an entry path for the allies." },
		{ quest = quest.demonsLair2, start = offerDemonsLair2, finish = finishDemonsLair2, waiting = "Disrupt the enemy chain of command by defeating 300 Oda Samurai Captains." },
		{ quest = quest.demonsLair3, start = offerDemonsLair3, waiting = "Enemy general Takigawa Kazumasu is in the temple. Defeat him and end this battle!" },
	})
end

-- Takigawa Kazumasu (9130078), the temple's aftermath: always handled, so Kanna's end never runs for a Hayato
local function takigawa(npc: Npc, user: User): boolean
	hayatoAdvancement.finishDemonsLair3(npc, user, user:quest(quest.demonsLair3))
	return true
end

-- Tae Sang (2091002), Tae Sang's House: 57144 and 57145
local function taeSang(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.movinOnMuLung, finish = finishMovinOnMuLung },
		{ quest = quest.muLungsContribution, start = offerMuLungsContribution, waiting = "Head west from Mu Lung to reach the Peach Farm. Tae Soo should be there." },
	})
end

-- Tae Soo (2091003), Peach Farm 1: 57145-57147
local function taeSoo(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.muLungsContribution, finish = finishMuLungsContribution },
		{ quest = quest.taeSooAndYou, start = offerTaeSooAndYou, finish = finishTaeSooAndYou, waiting = "Punish the Peach Monkeys and Reindeer before they ruin the farm." },
		{ quest = quest.forestHappenings, start = offerForestHappenings, waiting = "Mu Lung Temple is to the right of Mu Lung. Do Gong should be there." },
	})
end

-- Do Gong (2091001), Mu Lung Temple: 57147-57149
local function doGong(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.forestHappenings, finish = finishForestHappenings },
		{ quest = quest.muLungMojo, start = offerMuLungMojo, finish = finishMuLungMojo, waiting = "Two hundred Sage Cats. It will take that many to reveal the full truth, I am sure of it. Find them in the Virtuous Forest near the Peach Farm." },
		{ quest = quest.shadowOfChaos, start = offerShadowOfChaos, finish = finishShadowOfChaos, waiting = "You should investigate the Goblin Forest and see for yourself. It's in the Virtuous Forest." },
	})
end

-- Tokugawa Ieyasu (9130087), Dead Mine III, Npc.wz script Ranmaru_check_eNum: 57475 and 57476
local function tokugawa(npc: Npc, user: User): boolean
	return runSteps(npc, user, {
		{ quest = quest.sakunoBeckons, finish = finishSakunoBeckons },
		{ quest = quest.stopRanmaru, start = hayatoAdvancement.offerStopRanmaru, waiting = "#p9130090#'s altar is sealed for now. I am looking for a way in." },
	})
end

-- Kikkawa Motoharu (9130029), Momijigaoka: the Excellent Harness of A Gift from Shingen (57165)
function hayatoAdvancement.kikkawa(npc: Npc, user: User): boolean
	if not sengoku.isHayato(user.job) or not isStarted(user, quest.giftFromShingen) then
		return false
	end
	local harness = hayatoAdvancement.item.excellentHarness
	if user:hasItem(harness) then
		npc:sayOk(`That #b#t{harness}##k will fit any steed of the Takeda Cavalry. Take it to #b#p{npcId.takeda}##k.`)
		return true
	end
	npc:sayNext(`A harness for Shingen-Daimyo's gift? Then only the best will do: an #b#t{harness}##k, with the red cords of the Takeda.`)
	if not user:gainItem(harness) then
		npc:sayOk("Make room in your Etc inventory and I'll give you one.")
		return true
	end
	npc:sayOk(`Bring it to #b#p{npcId.takeda}##k. He'll know what to do with it.`)
	return true
end

local talks: { [number]: (npc: Npc, user: User) -> boolean } = {
	[npcId.takeda] = takeda,
	[npcId.sakuno] = sakuno,
	[npcId.mouri] = mouri,
	[npcId.haruaki] = haruaki,
	[npcId.hideyoshi] = hideyoshi,
	[npcId.tadakatsu] = tadakatsu,
	[npcId.takedaAtTheGates] = takedaAtTheGates,
	[npcId.takigawa] = takigawa,
	[npcId.taeSang] = taeSang,
	[npcId.taeSoo] = taeSoo,
	[npcId.doGong] = doGong,
	[npcId.tokugawa] = tokugawa,
	[npcId.kikkawa] = hayatoAdvancement.kikkawa,
}

-- The advancement and late-story NPCs of the shared cast: true once handled
function hayatoAdvancement.npcTalk(npc: Npc, user: User): boolean
	if not sengoku.isHayato(user.job) then
		return false
	end
	local talk = talks[npc.id]
	return talk ~= nil and talk(npc, user)
end

-- q57149p, Goblin Forest 2 (250010504) in01: into the user's copy of the Spiritual Wellspring for 57149
function hayatoAdvancement.wellspringPortal(user: User, _portal: Portal): boolean
	if not isStarted(user, quest.shadowOfChaos) then
		return true
	end
	if not isHunting(user, quest.shadowOfChaos) then
		user:message("The Yokai Sage is gone. Report to Do Gong in Mu Lung Temple.")
		return true
	end
	user:createInstance(event.wellspring, field.spiritualWellspring)
	return true
end

-- q57149m, Spiritual Wellspring (807050300): the Yokai Sage of 57149, once per private copy
function hayatoAdvancement.wellspring(user: User, here: Field): boolean
	if not isHunting(user, quest.shadowOfChaos) then
		return true
	end
	kannaJob.enterSolo(user, here.id, event.wellspring)
	if here:mobCount(mob.yokaiSage) == 0 then
		here:spawnMobs(mob.yokaiSage, spot.yokaiSage.x, spot.yokaiSage.y)
		user:progressMessage("The Yokai Sage guards the Spiritual Wellspring. Defeat it!")
	end
	return true
end

-- q57158p, Southern Gates (807050500) in00: into the battle for 57158-57160
function hayatoAdvancement.southernGatesPortal(user: User, _portal: Portal): boolean
	if isStarted(user, quest.demonsLair1)
		or (isCompleted(user, quest.demonsLair1) and not isCompleted(user, quest.demonsLair3)) then
		kannaJob.enterLate(user, field.southernGrounds)
		return true
	end
	user:message("The gates of Honnou-ji are barred. Speak with Takeda Shingen first.")
	return true
end

-- q57159p, Southern Grounds (807050501) in00: on to the Temple Plaza once 57158 is done
function hayatoAdvancement.southernGroundsPortal(user: User, _portal: Portal): boolean
	if isCompleted(user, quest.demonsLair1) and not isCompleted(user, quest.demonsLair3) then
		kannaJob.enterLate(user, field.templePlaza)
		return true
	end
	user:message("The Oda Samurai still hold the grounds. Clear the way first.")
	return true
end

-- q57160p, Temple Plaza (807050502) in00: Hayato's temple while Takigawa stands, else its aftermath
function hayatoAdvancement.templePlazaPortal(user: User, _portal: Portal): boolean
	if isStarted(user, quest.demonsLair3) then
		if isHunting(user, quest.demonsLair3) then
			kannaJob.enterLate(user, hayatoTemple)
			return true
		end
		kannaJob.enterLate(user, field.templeAftermath)
		return true
	end
	if isCompleted(user, quest.demonsLair3) then
		user:message("Honnou-ji Temple is quiet now. Takigawa Kazumasu has fallen.")
		return true
	end
	user:message("The temple doors are sealed. Defeat the Oda Samurai Captains first.")
	return true
end

-- q57160m on 807050503-807050505: Takigawa once per private copy, then the defeated general's talk
function hayatoAdvancement.temple(user: User, here: Field): boolean
	if here.id == field.templeAftermath then
		kannaJob.enterSolo(user, here.id, event.late)
		if here:findNpc(npcId.takigawa) == 0 then
			here:spawnNpc(npcId.takigawa, spot.takigawaNpc.x, spot.takigawaNpc.y)
		end
		user:openNpc(npcId.takigawa)
		return true
	end
	if here.id ~= hayatoTemple or not isHunting(user, quest.demonsLair3) then
		return true
	end
	kannaJob.enterSolo(user, here.id, event.late)
	if here:mobCount(mob.takigawa) == 0 then
		here:spawnMobs(mob.takigawa, spot.takigawa.x, spot.takigawa.y)
		user:progressMessage("Takigawa Kazumasu, one of the Four Heavenly Kings, blocks your way. Defeat him!")
	end
	return true
end

return hayatoAdvancement
