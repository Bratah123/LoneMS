--!strict
-- Secret Plaza 1 (931050010): the Resistance questions the demon and Ferdi invites the commander to join
local demon = require("lib/demon")
local story = require("lib/demon_story")

local belle = demon.npc.belle
local elex = demon.npc.elexMeeting
local brighton = demon.npc.brighton
local claudine = demon.npc.claudineMeeting
local j = demon.npc.jTreatment
local blackJack = demon.npc.blackJack
local checky = demon.npc.checky
local ferdi = demon.npc.ferdi

-- Where the Resistance members stand, for their speech balloons
local crowd = { { -90, -150 }, { 210, -150 }, { 100, -150 }, { -180, -100 }, { -260, -50 }, { 270, -50 } }

local function crowdBalloon(name: string)
	for _, spot in crowd do
		user:showDirectionEffect(story.effect(name), 1500, spot[1], spot[2])
	end
end

story.enter(user, field, demon.event.present)
local ferdiObject = field:findNpc(ferdi)
if ferdiObject ~= 0 then
	field:npcShow(ferdiObject, true)
end
story.begin(user)
story.talk(user, {
	{ speaker = belle, text = "Y-you really have wings." },
	{ speaker = elex, text = "Who are you? Did the Black Wings send you as a spy? Actually, that wouldn't make sense..." },
	{ speaker = brighton, text = "Keep your guard up. We still don't know what's going on." },
	{ speaker = claudine, text = "Who are you? What's your relationship with the Black Wings?" },
	{ player = true, text = "I have no idea who these Black Wings are. I've never heard of them. What do you want to know about me? I'm...not even sure where to begin..." },
	{ speaker = j, text = "Well, let's start with your name, your organization, your background... And, if you don't mind, I'd like to know about those wings on your back." },
	{ player = true, text = "My name is #h0#. I am not currently part of any organization...though I was once one of the Black Mage's Commanders. I rebelled against him, and we fought, but he defeated me. When I awoke, I saw what the man in the hat described. Oh, and I was born with these wings. My father was a demon." },
	{ speaker = claudine, text = "Wait, wait, wait. You were a Commander under the Black Mage? How? He's been sealed for hundreds of years!" },
})
story.balloon(user, "balloonMsg1/3", 2000, 600)
crowdBalloon("balloonMsg0/10")
user:delay(1500)
story.talk(user, {
	{ speaker = belle, text = "Sounds like someone has a screw loose to me. The experiments do that sometimes. One subject thought she was a violin." },
	{ player = true, text = "(Hundreds of years ago? What are they talking about? But...this place is so strange. How long have I been asleep? And...could the Heroes have sealed the Black Mage?)" },
	{ speaker = belle, text = "This makes no sense. What do you think, #p2159345#?" },
	{ speaker = blackJack, text = "It's no lie. That doesn't mean our guest isn't just crazy, though." },
	{ speaker = checky, text = "I'm with Black Jack on this one. Either our guest is crazy...or it's all true." },
	{ speaker = claudine, text = "If that's true, then our guest is from hundreds of years ago, back before the Black Mage was sealed. Wait, if you were a Commander, why did you rebel?" },
	{ player = true, text = "That is a personal matter. Now, since I answered your questions, you answer mine. Who are you people? And who are the Black Wings?" },
	{ speaker = j, text = "Like I said before, we're the Resistance. We're a group formed in secret to protect our home, the city of Edelstein, from the Black Wings." },
	{ speaker = j, text = "Those nasty folks that were using you like a battery were the Black Wings. They invaded Edelstein a while back, and have been draining energy from the city. We don't know why, but we do know that they're working for the Black Mage." },
	{ player = true, text = "They follow the Black Mage? I thought you said he was sealed." },
	{ speaker = elex, text = "He is. We think they're trying to find a way to release him again. And, to be fair, there have been a lot of recent events that hint that it could happen." },
	{ player = true, text = "The Black Mage is returning? That's excellent news..." },
	{ player = true, text = "That means I can still have my revenge!" },
	{ speaker = brighton, text = "Okay...you're kinda crazy, but I can see we're on the same side." },
	{ speaker = ferdi, text = "If you want revenge on the Black Mage, why don't you join us?" },
})
crowdBalloon("balloonMsg1/4")
story.talk(user, {
	{ speaker = claudine, text = "Headmaster, what are you saying...?" },
	{ speaker = brighton, text = "Are you crazy? This is obviously a trap! And even if it isn't, we'd be fools to trust a Commander of the Black Mage!" },
	{ speaker = ferdi, text = "Well... I'm happy to see everyone together on this! Ha!" },
	{ speaker = ferdi, text = "I trust #p2159345#'s judgment, and besides, we can use all the help we can get. Even if our new friend #bused to be#k a Commander, this is clearly no longer the case." },
	{ speaker = elex, text = "Besides, better to have the Commander here with us than with the Black Wings." },
	{ speaker = ferdi, text = "We can always use more members. As long as our goals are the same, we can work together." },
	{ player = true, text = "W-wait, what's going on? I'm still trying to catch up to the story here!" },
	{ speaker = belle, text = "There's no need to catch up. The decision has been made. If you want to fight the Black Mage, you'll have to go through the Black Wings, and you'll run into them the moment you leave this place. We have common enemies. Let's work together to bring them down!" },
	{ speaker = checky, text = "Caution is good. I don't expect you to fully trust us yet. We can work on that as we take the Black Wings apart, piece by piece." },
	{ player = true, text = "True... Very well. I will join you, for now." },
	{ player = true, text = "I realize this is overdue, but...allow me to thank you for saving me." },
	{ speaker = j, text = "You're quite welcome. Hearing that is a relief...I've never been betrayed by someone who thanked me." },
	{ player = true, text = "I am loyal to those who are loyal to me." },
	{ speaker = ferdi, text = "Works for me. All right, make yourself at home. Our secret base is your secret base, and all that." },
})
local arrived = user:quest(demon.quest.arrivalRecord)
if arrived.record ~= demon.arrivedRecord then
	arrived:setRecord(demon.arrivedRecord)
end
story.moveOn(user, demon.field.jobChangeRoom)
