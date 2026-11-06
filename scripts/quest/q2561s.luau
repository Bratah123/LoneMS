--!strict
-- Rest and Recover (2561), start script, Monkey (1096003) in Shallow Beach (3000100). The end needs the apple eaten
local cannoneer = require("lib/cannoneer")

local apple = cannoneer.item.apple

npc:sayNext("Ook, ook! Oook! Ook! Ook! Ook?!")
npc:sayNextPrev("I remember...I was on my way to Maple Island, to become an Explorer... What happened? What's going on?", { playerSpeaks = true })
npc:sayNextPrev("Oook! Ook! Ook! Oooook!")
npc:sayNextPrev("I was talking to the captain, and admiring the scenery, and... Balrog! Balrog attacked the ship! So... Did I fall overboard? Then, why am I alive? I know #bI can swim#k, but can I swim while unconscious? Maybe I can. Maybe I'm a natural swimmer!", { playerSpeaks = true })
npc:sayNextPrev("Ooook! Ook! Ook! (Huh, a little monkey...tapping its foot angrily. Actually, when I first woke up, that monkey was the only thing I saw...)")
npc:sayNextPrev(`Huh? Why are you waving your arms like that? Are you trying to tell me something? (The monkey took an apple out of the nearby chest. It looks delicious. But, what is he trying to tell you?)\r\n\r\n#i{apple}#`, { playerSpeaks = true })
if not npc:askAccept("Ook ook! Om nom nom! (The monkey looks frustrated that you don't understand him. He pretends to eat the apple. Wait, does he want YOU to eat it? That must be it! What a nice monkey.)") then
	npc:sayOk("The thing is, I don't like apples... Sorry, but no thanks.", { playerSpeaks = true })
	return
end
local holding = user:hasItem(apple)
if not holding and not user:canHold(apple) then
	npc:sayOk("(The monkey holds out the apple, but your Use inventory is full. Make some room first.)", { playerSpeaks = true })
	return
end
if not quest:start() then
	npc:sayOk("Ook? (The monkey tilts his head.)")
	return
end
if not holding then
	user:gainItem(apple)
end
npc:sayOk("(You have received a delicious-looking apple. You should eat it. Now...how do you open your Inventory? Was it the #bI#k key...?)", { playerSpeaks = true })
cannoneer.showHint(user, cannoneer.hint.inventory)
