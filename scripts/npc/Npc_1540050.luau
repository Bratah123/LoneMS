--!strict
-- Bobble, Star Planet Guide (1540050 in the lobbies, 1540211 in the plaza): explains Star Planet
local rewards = require("lib/star_planet_rewards")

-- Hidden guide 43748 completes once Bobble has handed over the guide book
local guideBook = 43748

local choice = npc:askMenu("Welcome to Star Planet! I'm Bobble. What would you like to know?", {
	"What is Star Planet?",
	"How do I earn Star Points?",
	"What are the daily goals?",
	"What do grades give me?",
})

if choice == 0 then
	if user:questState(guideBook) ~= 2 then
		user:quest(guideBook):completeWithoutAct()
	end
	npc:sayOk("Star Planet is a city of mini-games! Play in the Star Arena, earn Star Points, climb the grades and maybe become a #bShining Star#k.")
elseif choice == 1 then
	npc:sayOk("You earn Star Points by playing mini-games with other players in the Star Arena, by finishing your daily goals and by joining world events in the plaza.")
elseif choice == 2 then
	local lines = {}
	for _, questId in rewards.dailyGoals do
		local state = if user:questState(questId) == 2 then "done" else "open"
		table.insert(lines, `#b#y{questId}##k ({state})`)
	end
	npc:sayOk("Every day you have five goals: play 1, 5 and 10 games, and win 1 and 5 games. Finish them for Reward Points and Star Points!\r\n" .. table.concat(lines, "\r\n"))
else
	npc:sayOk("From grade 3 up, Pom Pom gives you a reward once per round: mount coupons, action skills and new game options. They last until the round ends or your grade falls.")
end
