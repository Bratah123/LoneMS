--!strict
-- Treatment Room (931050030): the commander remembers the fall and the lost locket, then walks to node 0
local demon = require("lib/demon")
local story = require("lib/demon_story")

local function thoughts(lines: { string })
	local talk: { story.Line } = {}
	for _, text in lines do
		table.insert(talk, { player = true, text = text })
	end
	story.talk(user, talk)
end

story.enter(user, field, demon.event.present)
story.begin(user)
thoughts({
	"Hmm...",
	"(Where am I? I don't recognize this place... It's not the cave I was in before... Ugh, everything hurts.)",
})
user:forcedInput("left")
user:delay(600)
user:forcedInput("none")
thoughts({
	"(This looks like a Treatment Room... Where am I? What happened to me?)",
	"(I must remember what happened...)",
	"(The Black Mage broke his promise and destroyed the southern part of Ossyria, where my mother and Damien were. He destroyed my home...)",
	"(My locket! Where is my locket?)",
	"(Did I lose it during the fight? That was all I have left from my family... No...)",
})
user:forcedInput("right")
user:delay(600)
user:forcedInput("none")
thoughts({
	"(I went to the Temple of Time to take revenge on the Black Mage... On the way, I let #p2151009# go, to get away from the Commanders. #p2159309# tried to stop me, but I was determined... Say, I wonder how the Heroes did?)",
	"(The Black Mage was too powerful for me. I knew he would be, but I thought I could do at least a little damage. All I managed was breaking his barrier and tearing his robe... How pathetic.)",
	"(But... How did I survive? The Black Mage would never have spared me. Did someone else get involved? The Heroes...?)",
	"(Ugh, now I have a headache. I don't even know where I am now. This place is so strange. And yet...does this mean Maple World wasn't destroyed?)",
})
user:forcedInput("left")
user:delay(600)
user:forcedInput("none")
thoughts({ "(I should check on myself. I'm going to need my Demon Fury no matter what... But how much is left?)" })
story.balloon(user, "balloonMsg0/13", 2000, 1500)
thoughts({
	"(No! My Demon Aegis is so weak...I've never seen it this bad. Almost all of my power and abilities are gone. How could this happen?)",
	"(I can hardly fight like this. That man with the hat... He doesn't look dangerous, but I can't trust anyone.)",
	"(It's going to take time to build my power back up, and sitting here won't accomplish anything. I need to go.)",
})
user:forcedInput("left")
