--!strict
-- Star Planet rewards: the codes the user:claim* bindings return and their words
local M = {}

M.claim = {
	done = 0,
	closed = 1,
	notEligible = 2,
	alreadyClaimed = 3,
	inventoryFull = 4,
	notEnough = 5,
	notFound = 6,
	tooSoon = 7,
	queueFull = 8,
	invalid = 9,
}

local refusals: { [number]: string } = {
	[M.claim.closed] = "Star Planet is resting right now. Please come back a little later.",
	[M.claim.notEligible] = "You don't meet the conditions for that reward yet.",
	[M.claim.alreadyClaimed] = "You have already received that this time around.",
	[M.claim.inventoryFull] = "Please make some room in your inventory first.",
	[M.claim.notEnough] = "You haven't done enough for that yet. Keep playing!",
	[M.claim.notFound] = "I don't have anything like that for you.",
	[M.claim.tooSoon] = "Please wait a little before trying again.",
	[M.claim.queueFull] = "The Electronic Display is full of messages right now. Please try again later.",
	[M.claim.invalid] = "I can't accept that.",
}

function M.refusal(code: number): string
	return refusals[code] or "Something went wrong."
end

M.pets = { sierra = 5000408, ryan = 5000409 }
M.dailyGoals = { 43110, 43210, 43310, 43410, 43510 }

return M
