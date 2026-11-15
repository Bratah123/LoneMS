--!strict
-- Map.wz onUserEnter explorationPoint (town fields such as Henesys)
local zero = require("lib/zero")
local mercedes = require("lib/mercedes")

require("lib/shade_maple").showCamila(user)

if mercedes.isMercedes(user) then
    if field.id == mercedes.field.ellinia and user:quest(24046).state == 1 then
        mercedes.mark(user, 24094)
    elseif field.id == mercedes.field.muYoung and user:quest(24079).state == 1 and not user:quest(24079):canComplete() and user.instanceId == 0 then
        user:createInstance("mercedes_mu_young", mercedes.field.muYoung)
    end
end

if user.job == 0 and field.town then
	log(`{user.name} explored {field.name}`)
end

if field.id == zero.field.henesys and zero.isZero(user) and not zero.skipTalkShown(user) then
	zero.storySkipTalk(user, user:speaker(zero.npc.mapleAdministrator))
end
