--!strict
-- Node 1 of Space Station Hectare 1 (552000010): Burke's warning, the bounty, then the guards attack
local direction = require("lib/direction")
local tutorial = require("lib/jett_tutorial")

-- newPirate/attack_tuto: 5 frames of 180 ms
local attackHintMs = 900

local burke = tutorial.npc.burke
local me, by = tutorial.me, tutorial.by
local image = tutorial.balloonImage

user:forcedInput("none")
tutorial.talk(user, {
	me("I'm not walking outta here until I clear this mess up!"),
	by(burke, "This whole thing stinks of jealousy! We're the only commoners with a direct line to the king. I guarantee that put a thorn under somebody's seat. Some blasted fool out there wants to put a smudge on the name of every bounty hunter in the galaxy!"),
	me("You think it was an inside job? Someone at the palace?"),
})
tutorial.balloon(user, image.silence)
tutorial.talk(user, {
	me("I guess they didn't think too hard about who they picked to run a scheme on... Somebody's gonna pay for ruining my day."),
	by(burke, "We can figure out who to work on later. Somebody had access to the king and somebody took him down. How many people do you think could get through those defenses besides us?"),
	by(burke, "I guarantee that's what everybody's gonna think. No matter how hard we try to convince these jackboots that we were trying to help, they're just gonna see an outsider with a little too much blood on their hands. You have to escape and you have to do it right now."),
})
tutorial.balloon(user, image.exclaim)
tutorial.screen(user, if user.gender == tutorial.kFemale then "pendant_w" else "pendant_m")
user:delay(tutorial.screenMs.pendant)
tutorial.talk(user, {
	by(burke, "Did you just get that transmission?! That bounty is ludicrous! We're going to have every hunter from here to Zorg on our tails. We can't waste a second."),
})
tutorial.balloon(user, image.exclaim)
tutorial.spawnGuards(user, field)
tutorial.talk(user, {
	by(burke, "It's the guards from the royal palace! They must be buying time until the rest of the force gets here. We need to be gone before that happens!"),
	me("You're sending those pieces of junk after ME? I thought I had a better reputation than that."),
})
tutorial.balloon(user, image.outOfTheWay)
user:showDirectionEffect(tutorial.effect("newPirate/attack_tuto"), attackHintMs, 0, 0)
user:progressMessage("Eliminate all Guards.")
direction.finish(user)
