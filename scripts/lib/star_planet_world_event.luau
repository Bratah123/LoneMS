--!strict
-- Star Planet world events: the kinds the user:*StarPlanetEventPrize bindings take
local rewards = require("lib/star_planet_rewards")

local M = {}

M.kind = {
	luckyTicket = 0,
	bingo = 1,
	rps = 2,
}

local prizeNames: { [number]: string } = {
	[M.kind.luckyTicket] = "the Lucky Ticket grand prize",
	[M.kind.bingo] = "first place in Star Bingo",
	[M.kind.rps] = "last player standing in 1 vs 100 Rock-Paper-Scissors",
}

-- The prize talk of a quest start script, true when the prize was handed out
function M.givePrize(npc: Npc, user: User, kind: number): boolean
	if not user:hasStarPlanetEventPrize(kind) then
		npc:sayOk("I don't have a prize waiting for you right now.")
		return false
	end
	if not npc:askYesNo(`Congratulations on {prizeNames[kind]}! Would you like your special prize now?`) then
		return false
	end
	local code = user:claimStarPlanetEventPrize(kind)
	if code ~= rewards.claim.done then
		npc:sayOk(rewards.refusal(code))
		return false
	end
	npc:sayOk("Here is your prize. It stays with you for 7 days, so enjoy it!")
	return true
end

return M
