--!strict
-- 38044 Fairy Fountain, npcSpeech order 1 (Fountainhead Pillar 1033220): the Fairy Fountain Water
local shade = require("lib/shade")

require("lib/shade_maple").speechGift(npc, user, shade.item.fountainWater, {
	{ me = "(This must be the Fountainhead Pillar. The water flowing from it shimmers with a pure light.)" },
}, "(You scooped up some #t4034075#. Now to wake the elves.)")
