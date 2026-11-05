--!strict
-- Strange Dream (22000), start script, Anna (1013100): Evan tells his mother about the dream
local evan = require("lib/evan")

npc:sayNext("Did you sleep well, Evan?")
npc:sayNextPrev("#bYes, what about you, Mom?#k", { playerSpeaks = true })
npc:sayNextPrev("I did as well, but you seem so tired. Did the thunder and lightning last night keep you up?")
npc:sayNextPrev("#bOh, no. It's not that, Mom. I just had a strange dream last night.#k", { playerSpeaks = true })
npc:sayNextPrev("A strange dream? What kind of strange dream?")
npc:sayNextPrev("#b(You explain that you met a Dragon in your dream.)#k", { playerSpeaks = true })
if not npc:askAccept("Hahaha, a Dragon? That's incredible. I'm glad he didn't swallow you whole! You should tell Utah about your dream. I'm sure he'll enjoy it.") then
	npc:sayOk("Don't you want to tell Utah about it? Go on, I'm sure he'd love to hear it.")
	return
end
if not quest:start() then
	return
end
npc:sayOk("#bUtah#k went to the #b#m100030102##k to feed the Bull Dog. You'll see him right outside.")
evan.tutorialImage(user, "s20", 1)
