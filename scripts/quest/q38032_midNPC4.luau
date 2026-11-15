--!strict
-- 38032 Faraway Land, npcSpeech order 4 (Bruce 1012111): the Maple Map
local shade = require("lib/shade")

require("lib/shade_maple").speechGift(npc, user, shade.item.stanMap, {
	"You need the #r#t4034060##k? Ah, Stan's map. Yes, I borrowed it for my research on the golems around here.",
}, "Here, take it back to #bChief Stan#k. Tell him thanks for lending it to me.")
