--!strict
-- Pom Pom (1540100, also 1540109 by script name): rewards, EXP coupon, daily goals
local rewards = require("lib/star_planet_rewards")

local choice = npc:askMenu("Hello, star! What can Pom Pom do for you today?", {
	"Receive my grade reward",
	"Receive my Shining Star reward",
	"Receive my unpaid Star Points",
	"Receive my EXP coupon",
	"Complete my daily goals",
})

if choice == 0 then
	local code = user:claimStarPlanetGradeReward()
	if code == rewards.claim.done then
		npc:sayOk("Here is your grade reward! It lasts until the end of this round, so enjoy it while you can.")
	else
		npc:sayOk(rewards.refusal(code))
	end
elseif choice == 1 then
	if not user:isStarPlanetShiningStar() then
		npc:sayOk("This reward is only for our Shining Stars. Maybe next round!")
		return
	end
	local pet = npc:askMenu("Congratulations, Shining Star! Which companion would you like to take along?", {
		"#i5000408# Jr. Sierra",
		"#i5000409# Jr. Ryan",
	})
	local code = user:claimShiningStarReward(if pet == 0 then rewards.pets.sierra else rewards.pets.ryan)
	if code == rewards.claim.done then
		npc:sayOk("Here are your Shining Star rewards! Shine bright!")
	else
		npc:sayOk(rewards.refusal(code))
	end
elseif choice == 2 then
	local paid = user:claimUnpaidStarPoint()
	if paid > 0 then
		npc:sayOk(`Here are the #b{paid}#k Star Points you had waiting.`)
	else
		npc:sayOk("You don't have any Star Points waiting for you.")
	end
elseif choice == 3 then
	local percent = user:starPlanetExpGauge()
	if not npc:askYesNo(`Your EXP gauge is at #b{percent}%#k today. Would you like your EXP coupon now? You can only receive one a day.`) then
		return
	end
	local code, coupon = user:redeemStarPlanetExpGauge()
	if code == rewards.claim.done then
		npc:sayOk(`Here you go: #i{coupon}# #t{coupon}#. It disappears after a day, so use it soon!`)
	else
		npc:sayOk(rewards.refusal(code))
	end
else
	local completed = 0
	for _, questId in rewards.dailyGoals do
		if user:questState(questId) == 1 and user:completeStarPlanetDailyGoal(questId) == rewards.claim.done then
			completed += 1
		end
	end
	if completed > 0 then
		npc:sayOk(`You completed #b{completed}#k daily goal(s)! Here are your Reward Points and Star Points.`)
	else
		npc:sayOk("You don't have a finished daily goal to turn in. Keep playing!")
	end
end
