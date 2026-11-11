--!strict
-- Secret Trade Request (53242), start script, Han the Broker (2111007)
local jett = require("lib/jett")

if not jett.isJett(user) or user.job == jett.job.jett4 or user.level < jett.secretTradeLevel then
	return
end
jett.offerSecretTrade(npc, user, quest)
