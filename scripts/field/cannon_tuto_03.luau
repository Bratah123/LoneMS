--!strict
-- Node 1 of the ship (3000000): Balrog attacks, throws the user overboard, and the monkey scene follows
local cannoneer = require("lib/cannoneer")
local direction = require("lib/direction")

local ids = cannoneer.npc
local effect = cannoneer.effect

local balrogX, balrogY = 2000, -20
local crewX, crewY = 2108, -82
-- Where each Direction4 visual sits: over Balrog, over the crew, over the user
local balrogEffectY = -200
local crewEffectY = -169
local userEffectY = -100
-- An effect duration of 0 plays the visual once
local once = 0
local shown = 2000

local function onNpc(path: string, objectId: number, y: number, durationMs: number)
	user:showDirectionEffect(path, durationMs, 0, y, { npc = objectId })
end

local function onUser(path: string, y: number, durationMs: number)
	user:showDirectionEffect(path, durationMs, 0, y)
end

if not cannoneer.isTutorialBeginner(user) then
	direction.finish(user)
	return
end

local summon = field:spawnNpc(ids.balrogSummonEffect, balrogX, balrogY)
onNpc("Effect/Summon.img/15", summon, 0, once)
user:fieldSound("cannonshooter/summon")
user:delay(2000)

field:removeNpc(field:findNpc(ids.skipper))
field:removeNpc(field:findNpc(ids.reiting))
local balrog = field:spawnNpc(ids.jrBalrog, balrogX, balrogY)
local crew = field:spawnNpc(ids.skipperAndReiting, crewX, crewY)
field:npcAction(crew, "scared")
onNpc(effect("balog/0"), balrog, balrogEffectY, shown)
user:delay(500)

field:npcAction(balrog, "attack2")
user:delay(1000)

onNpc(effect("npc/0"), crew, crewEffectY, shown)
field:npcAction(balrog, "attack1")
user:delay(1000)

user:fieldSound("Party1/Failed")
onUser(effect("User/0"), userEffectY, shown)
user:delay(1000)

user:forcedInput("left")
user:delay(150)
user:forcedInput("none")
cannoneer.face(user, 2)
user:delay(1000)

field:npcAction(balrog, "attack2")
onNpc(effect("npc/1"), crew, crewEffectY, shown)
cannoneer.face(user, 2)
user:delay(500)

onUser(effect("User/1"), userEffectY, shown)
cannoneer.face(user, 5)
user:delay(1000)

field:npcAction(balrog, "attack2")
user:fieldSound("cannonshooter/Attack1")
cannoneer.face(user, 5)
user:delay(1100)

field:npcAction(balrog, "attack1")
onNpc(effect("balog/0"), balrog, balrogEffectY, shown)
onNpc("Mob/8150000.img/attack2/info/effect", balrog, 0, once)
user:fieldSound("cannonshooter/Attack1")
user:delay(1000)

onUser("Mob/8150000.img/attack2/info/hit", 0, once)
onUser(effect("User/2"), userEffectY, shown)
user:forcedInput("jumpRight")
cannoneer.face(user, 2)
user:delay(500)

user:forcedInput("none")
user:delay(500)

field:npcAction(balrog, "attack2")
cannoneer.face(user, 2)
user:delay(500)

onUser("Mob/8150000.img/attack1/info/hit", 0, once)
user:fieldSound("cannonshooter/Attack1")
user:forcedInput("jumpRight")
cannoneer.face(user, 1)
user:delay(500)

-- The user staggers back and forth before the last blow
for _ = 1, 2 do
	user:forcedInput("right")
	user:delay(200)
	user:forcedInput("left")
	user:delay(200)
end
user:forcedInput("right")
user:delay(150)
user:forcedInput("none")
user:delay(500)

field:npcAction(balrog, "attack")
user:fieldSound("cannonshooter/Attack2")
onNpc(effect("balog/1"), balrog, balrogEffectY, shown)
user:delay(300)

-- The last blow drives the user onto the jump pads at the stern and over the side
user:forcedInput("right")
onUser(effect("User/3"), userEffectY, shown)
cannoneer.face(user, 2)
user:delay(2000)

field:npcResetAction(balrog)
field:removeNpc(balrog)
field:removeNpc(crew)
field:removeNpc(summon)
cannoneer.skipTo(user, cannoneer.field.monkeyDirection)
