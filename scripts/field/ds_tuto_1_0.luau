--!strict
-- Temple of Time Corridor 2 (927000010): the Commanders' meeting, the new orders, then the walk to node 0
local demon = require("lib/demon")
local story = require("lib/demon_story")

local vonLeon = demon.npc.vonLeon
local arkarium = demon.npc.arkariumSpeaker
local orchid = demon.npc.orchid

story.enter(user, field, demon.event.past)
story.begin(user)
story.face(user, "left")
story.talk(user, {
	{ speaker = vonLeon, text = "Are all the Commanders here, aside from those away on missions? Good. Let's begin the meeting." },
	{ speaker = arkarium, text = "Until the mighty Black Mage finishes his plan, we must not relax for even a moment! We are still vulnerable to attack, and must remain on guard while the Black Mage is distracted. Now, #h0#, I heard you uncovered some interesting information." },
	{ player = true, text = "Yes...I have discovered a resistance group has formed in secret, and is building a force to move against us." },
	{ speaker = arkarium, text = "Resistance? Ha! There's no one left in this world that can resist us. I've even heard some of the rabble calling them #rHeroes#k. Isn't that precious?" },
	{ speaker = orchid, text = "Of course, I'm a little excited to see them scramble around in their last-ditch panic. Might make for some entertaining fights. They certainly didn't put up much resistance when we took Ereve. Or when I eliminated the Castellan." },
	{ speaker = arkarium, text = "The battle at Ereve was easy because of the Black Mage's involvement, not because of your power, #p2159339#. Watch your tongue." },
	{ speaker = orchid, text = "Well... Since the Black Mage took care of everything, I didn't have to use my full power. So, there." },
	{ player = true, text = "Lotus seems very busy... What are you doing here, Orchid? Are you not working with Lotus?" },
	{ speaker = orchid, text = "Lotus is the one who's too busy for me! I was GOING to go back my twin up...you don't have to bug me about it. You guys are too uptight, anyway." },
	{ speaker = vonLeon, text = "...This meeting is not going anywhere..." },
	{ speaker = arkarium, text = "Have you ever noticed that when #p2159339# opens her mouth, our meetings grind to a halt? Funny, that. As for the Heroes, I'm sure #h0# has a plan to deal with them." },
	{ speaker = arkarium, text = "Since you brought down the Goddess of Time, I'm sure these pathetic 'Heroes' will be no match for you." },
	{ player = true, text = "...They will not be so easy to eliminate. Unlike most foes, the Heroes fight for others, not themselves. They are special, because they have chosen to protect the world, rather than struggle desperately. That makes them dangerous. And I'll remind you, I only stunned the Goddess. The Black Mage was the one to defeat her, of course." },
	{ speaker = arkarium, text = "Goodness, how modest of you! That must be why you're the Black Mage's favorite. You really just put the rest of us to shame, don't you? My, my, my..." },
})
story.balloon(user, "balloonMsg0/10", 2000, 1500)
story.talk(user, {
	{ speaker = vonLeon, text = "#p2159309#, I've heard enough from you. #h0# stunned the Goddess of Time, allowing for our victory. THAT was the turning point in the battle. Accept it." },
	{ speaker = vonLeon, text = "Besides, you were credited for blinding the Goddess. What more do you want, #p2159309#?" },
	{ speaker = arkarium, text = "Oh, I don't want anything. I'm just...making observations. Shouldn't we move on with the meeting? The Heroes will be taken care of, but what of the remaining resistance group?" },
	{ speaker = vonLeon, text = "As commanded, they have been completely eliminated." },
	{ speaker = arkarium, text = "Oh, I see!" },
	{ speaker = orchid, text = "I have a question, actually. Why has the Black Mage changed our orders? I mean, if we destroy everything, who will be left to rule over...?" },
	{ player = true, text = "Destroy everything? Did the Black Mage order such a thing? I received no such order." },
	{ speaker = arkarium, text = "Oh, yes! I forgot. You seemed so tired from your epic battle against the Goddess, I didn't even mention the new orders to you." },
	{ speaker = arkarium, text = "You see, our great leader, the Black Mage, ordered all of us, except you, to eliminate everything. And I mean, EVERYTHING!" },
})
story.balloon(user, "balloonMsg1/18", 2000, 1500)
story.talk(user, {
	{ speaker = vonLeon, text = "Indeed. For example, I saw Leafre burned to cinders. Nothing remained..." },
	{ speaker = arkarium, text = "The Black Mage told us to show the world the price of resistance, so we began eliminating areas suspected of treachery. I think we did rather well." },
	{ speaker = vonLeon, text = "Yes... There are only a few remaining dragon servants left." },
	{ player = true, text = "Wait, wait. Did the Black Mage not promise that he would not attack the Southern Region? Which parts were destroyed?" },
	{ speaker = arkarium, text = "Which parts? Ha! All of them, of course! We took our orders quite seriously. Why...is something bothering you?" },
})
story.balloon(user, "balloonMsg0/11", 2000, 1500)
story.talk(user, {
	{ player = true, text = "...Please excuse me. There is a matter I must attend to." },
	{ speaker = arkarium, text = "Hold it right there! No matter how favored you are by the Black Mage, you follow orders. No one has dismissed you yet. Sit down. THAT is an order." },
})
user:forcedInput("right")
