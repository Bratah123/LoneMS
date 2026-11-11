--!strict
-- Nautilus Bunkroom (552000050): Kyrin and Black Bark question the Jett, then level 10 and the Basic Fist
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
local me, by = tutorial.me, tutorial.by
local kyrin = tutorial.npc.bunkroomKyrin
local bark = tutorial.npc.bunkroomBlackBark
tutorial.beginWalk(user)
user:forcedInput("none")
tutorial.talk(user, {
	by(kyrin, "You're up. How ya feeling? Any concussions? Fuzzy vision? Head injury rage?"),
	me("What's going on...? Are you the... royal guards? I didn't do anything!"),
	by(bark, "Yep, definitely a concussion... Relax, cowpoke! You're safe here with us scallywags."),
	by(kyrin, "Calm yourself down before I shackle you to the bed. You're on board the Nautilus and I'm her captain, Kyrin."),
	by(kyrin, "Bark tells me you're from... space? Why did you come to Maple World?"),
	me("(Maple... World? I've never even heard of that! This place must be a real dump to get left off the galactic charts.)"),
	me("(I'd better keep low for now... let these outlaws think I'm not a threat. They saved my backside, but a bounty as big as mine has a funny way of changin' people's minds.)"),
	me("I was on a space-vacation when my ship's converter fan pooped out. Lucky for me your, planet was close and soft enough to touch down on."),
	by(bark, "Y-You're sayin' you came from OUTER SPACE?! Hahahahaha! Captain, you don't believe this nonsense, do you?"),
	by(kyrin, "(I knew that ship wasn't regular old Maple tech. I wonder how much I could make off of a real live alien...)"),
	by(kyrin, "Put your tongue back in your mouth, Bark. Tell me about your ship, alien. It was awfully small to be pumping out that kind of power. You sure you're not just trying to cover up some secret government experiment?"),
	by(bark, "Captain... You gotta be kidding..."),
	me("My kin figured out focus-beam propulsion a hundred years ago. You can believe whatever you want, but it works."),
	by(kyrin, "(With that kind of power, the Nautilus would be unstoppable! I am gonna be SO RICH.)"),
	by(kyrin, "We'll help you fix up your craft. In the meantime, you need to stay here and rest. I'll make sure the crew gives you a wide berth."),
	by(bark, "If the Captain likes you, so do I. That's why I'm gonna give you back all the stuff I stole from you when you crashed."),
	by(kyrin, "Good show of hospitality there, Bark. That's a fancy looking gun you've got, alien, but what's with the busted up chunk of rock?"),
	me("(That light... It has to be the core! B-but, it's all broken!)"),
	by(bark, "Oh! I know that look! This is the thing you were looking for at the crash, ain't it?"),
	me("That's the one. Thanks for... giving it back to me. I'll make it up to you."),
	by(kyrin, "Ha! I'd be careful about what you say around old Black Bark. He never forgets a debt!"),
	me("(These outlaws should be the perfect bunch to keep me hidden for now. All I've gotta do is stick with them and lay low.)"),
	by(kyrin, tutorial.stretchYourLegsLine),
})
user:progressMessage("Follow the arrow and move to the portal.")
tutorial.talk(user, { me("(Even this tiny fragment of the Core is giving off a lot of power. I may make it yet.)") })
if not tutorial.handOff(user) then
	direction.finish(user)
	return
end
tutorial.talk(user, {
	me("(If I'm gonna surround myself with outlaws, I need my gun at my side.\r\nJust need to open my inventory first. I wonder if the #bI#k key still works.)"),
})
direction.finish(user)
