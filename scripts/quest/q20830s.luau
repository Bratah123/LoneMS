--!strict
-- A Much-Needed Break (20830) start, Kimu (1102101) in the Drill Hall (130030103): the Electrolyte Drink
local tutorial = require("lib/cygnus_tutorial")

local drink = tutorial.item.electrolyteDrink

if not npc:askYesNo("Okay! You've earned a re-hydration break! Drink this, and don't faint on me!") then
	npc:sayOk("I said, DRINK IT!")
	return
end
if not user:canHold(drink) then
	npc:sayOk("Your Use inventory is full! Make some room so I can give you your drink.")
	return
end
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
user:gainItem(drink)
tutorial.showLesson(user, tutorial.lessonHint.drink)
npc:sayOk("Press the hotkey #bI#k to open your inventory, then double-click the drink to enjoy your cool refreshment! And you WILL enjoy it!")
