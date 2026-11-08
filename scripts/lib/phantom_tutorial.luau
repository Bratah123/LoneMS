--!strict
-- The Phantom tutorial: Gaston's plan, Kidan, the Grand Pavilion scene and the 1st job in Lumiere
local direction = require("lib/direction")
local phantom = require("lib/phantom")

local tutorial = {}

local me = phantom.me
local by = phantom.by
local npcId = phantom.npc

-- A Proper Introduction (25000) from Gaston: the plan, an accept and the quest started
function tutorial.offerIntroduction(npc: Npc, user: User, quest: Quest)
	phantom.talk(npc, {
		by(npcId.gastonAirship, "Master, we are right above Ereve. The assembly in the Grand Pavilion is about to begin. Everyone of note in Maple World is there."),
		me("Including the woman who claims to be the true heir of the Empress. It would be rude to keep an audience waiting."),
		by(npcId.gastonAirship, "The guards are on high alert for any trespassers, so you will have to be quite sparing in your approach. Slip through the Knights' Chamber and into the Pavilion unnoticed."),
		me("Sparing is my middle name. Well, one of them."),
	})
	if not npc:askAccept("Shall I open the hatch, Master?") then
		phantom.close(npc, by(npcId.gastonAirship, "As you wish. Do take your time, the Empress isn't going anywhere."))
		return
	end
	if not quest:start() then
		phantom.close(npc, me("#b(Something's not right. I should try again in a moment.)#k"))
		return
	end
	phantom.close(npc, by(npcId.gastonAirship, "The hatch is just behind you, Master. Press up there and you will be outside. Do try not to fall off."))
end

-- The Knights' Chamber guards, once per copy of the chamber
function tutorial.spawnGuards(field: Field)
	if field:mobCount() > 0 then
		return
	end
	for _, guard in phantom.chamberGuards do
		field:spawnMobs(guard.mob, guard.x, guard.y)
	end
end

-- Kidan (1402001) takes the Phantom for a late recruit and sends him to the Grand Pavilion
function tutorial.kidanTalk(npc: Npc, user: User)
	if not phantom.isNewPhantom(user) then
		npc:sayOk("The assembly is in session. Move along.")
		return
	end
	phantom.talk(npc, {
		by(npcId.kidan, "You there! What are you doing in the Knights' Chamber at this hour?"),
		me("#b(Caught! Keep calm. A smile has gotten me out of worse.)#k"),
		by(npcId.kidan, "Wait... You must be one of the new recruits. Where on earth is your uniform? The assembly is about to begin!"),
		me("Ah, yes, the uniform. Terribly sorry, sir, first day jitters."),
	})
	phantom.close(npc, by(npcId.kidan, "Grab a spare from the rack by the door and get to the Grand Pavilion. And not a word out of you in there!"))
end

-- The Grand Pavilion: Hilla's claim, Skaia, and the Phantom's entrance
function tutorial.grandPavilion(user: User, field: Field)
	local hillaGuardX = { -209, -282, -59 }
	local npcY = -7
	direction.begin(user, { lock = false })
	user:screenEffect(phantom.effect.grandPavilion)
	user:forcedInput("none")
	user:delay(2000)
	direction.talk(user, {
		me("(Looks like I'm not too late. Everyone's here, but nothing has started yet. I'll just grab one of these empty seats...)"),
	})
	user:forcedInput("right")
	user:delay(1500)
	user:forcedInput("none")
	user:delay(500)
	direction.talk(user, {
		me("(Cygnus and her knights look very serious. Can't say that I blame them.)"),
		me("(The senators don't seem so thrilled either. I wonder what they're thinking? Maybe I can get closer...)"),
	})
	user:delay(2000)
	direction.talk(user, {
		by(npcId.kiriga, "Could it be true? Could Cygnus have been a fake this whole time?"),
		by(npcId.kidis, "Are you listening to yourself? How could that even be possible? Cygnus is the empress now and she'll be the empress tomorrow!"),
		by(npcId.kibelu, "I'm not arguing that she's a total impostor, but if there really is someone with the treasure of Ereve..."),
		by(npcId.kiman, "Aria was supposed to have valued that gem above all other things. She was going to pass it on to the rightful heir."),
		by(npcId.kiriga, "If someone other than Cygnus belongs to Aria's bloodline... everything we've worked for could be in jeopardy."),
		by(npcId.kibelu, "I won't betray Cygnus after all she's done for Ereve, but I can't ignore the legitimacy of this woman's claims either!"),
		by(npcId.kiman, "The Maple World alliance was just about to form a unified front. Most of these people are here because they trusted Cygnus."),
		by(npcId.kidis, "We could stand here and speculate all day. I think it is time we let this accuser speak for herself. Shhh... She's here."),
	})
	user:delay(500)
	direction.talk(user, { me("(The director of this convoluted play finally arrives.)") })
	user:screenEffect(phantom.effect.hilla)
	user:fieldSound(phantom.sound.hilla)
	user:delay(1200)
	local spawned = { field:spawnNpc(npcId.hilla, -131, npcY) }
	for _, x in hillaGuardX do
		table.insert(spawned, field:spawnNpc(npcId.hillaGuard, x, npcY))
	end
	user:delay(4500)
	direction.talk(user, {
		by(npcId.hilla, "Thank you all for coming! I am Hilla, and I am here to tell you that I am the true heir to the Empress's throne."),
		by(npcId.cygnus, "..."),
		by(npcId.neinheart, "We're here to prove that you're lying."),
		by(npcId.hilla, "So you would like to think. But let me tell you an old tale the people of Ereve seem to have conveniently forgotten. A tale of Aria, the empress during the time of the Black Mage's reign..."),
		me("(Aria...)"),
		by(npcId.hilla, "There was a persistent story of a gem that Aria clung to. The treasure called Skaia, passed down from empress to empress to protect them."),
		by(npcId.irena, "The stories about Aria's possession of Skaia are not in question, but there are no records of what powers the jewel actually possessed..."),
		by(npcId.hilla, "I stand before you with proof of my lineage and you argue semantics? I have the jewel, not Cygnus!"),
		by(npcId.eckhart, "So that's your argument?"),
		by(npcId.hilla, "That is the truth."),
		by(npcId.oz, "How can you prove that the Skaia you have is real? It could be a fake."),
		by(npcId.hilla, "The only people in Maple World who would have even seen its picture are here today. That means all of YOU are the proof that my Skaia is real!"),
		by(npcId.hawkeye, "Listen to what you're saying! Jewels can be forged. There is no way we can be certain the one you have is the real thing."),
		by(npcId.hilla, "Then answer me this: why is Lady Cygnus so frail? If she is indeed the true heir, she would not be overpowered by Shinsoo's strength."),
		by(npcId.mihile, "Such insolence!"),
		by(npcId.cygnus, "She is right. I am unable to fully absorb Shinsoo's power. If this woman questions my validity as your empress, we must at least allow her to speak, or we will be no better than the Black Mage..."),
		by(npcId.neinheart, "Lady Cygnus!"),
		me("(Her voice is shaking like a leaf, but her eyes are firm. She really is Aria's niece.)"),
		by(npcId.hilla, "It is said that Skaia will shine in the hands of an Empress. It shines in my hands. Will it shine in yours, little Cygnus?"),
	})
	user:screenEffect(phantom.effect.skaia)
	user:fieldSound(phantom.sound.skaia)
	user:delay(7500)
	direction.talk(user, {
		by(npcId.cygnus, "Ah..."),
		by(npcId.hilla, "Not even a flicker. What more do you need?"),
		by(npcId.hawkeye, "We still don't even know if that stone is real."),
		by(npcId.irena, "When Shinsoo returns, she'll reveal the truth. You cannot believe that woman's words."),
		by(npcId.hilla, "Acknowledge me as the real empress and step away from this charade before it's too late. I'll give you some time to reconcile yourself with the truth."),
		me("(Gaston should be ready about now. Time to take the plunge!)"),
	})
	user:screenEffect(phantom.effect.phantom)
	user:delay(1500)
	direction.talk(user, { me("Jumping ahead of ourselves, aren't we?") })
	user:delay(500)
	phantom.markRecord(user, phantom.quest.introductionRecord)
	for _, objectId in spawned do
		field:removeNpc(objectId)
	end
	direction.finish(user)
end

-- Lumiere: the second video, level 10, the 2400 job, the gear and the real skills
function tutorial.firstJob(user: User): boolean
	local gifts = phantom.withMedal(user, {
		[phantom.item.powerElixir] = phantom.kFirstJobElixirs,
	}, phantom.medal.heroNoMore)
	if not user:canExchange(gifts) then
		user:message("Make room in your Equip and Use inventories, then step back onto this deck.", "notice")
		return false
	end
	direction.begin(user)
	user:playVideo(phantom.video.awakening)
	direction.finish(user)
	phantom.growTo(user, phantom.kFirstJobLevel)
	phantom.allApToLuk(user)
	local quest = user:quest(phantom.quest.properIntroduction)
	if quest.state ~= phantom.kCompleted and not quest:complete() then
		quest:forceComplete()
	end
	if not user:setJob(phantom.job.phantom1) then
		log(`[Phantom] character {user.id} could not become job {phantom.job.phantom1}`)
		return false
	end
	user:wearNewEquip(phantom.item.cane)
	user:wearNewEquip(phantom.item.carte)
	user:exchange(gifts)
	phantom.forgetTutorialSkills(user)
	phantom.teachSkills(user, phantom.firstJobSkills)
	return true
end

return tutorial
