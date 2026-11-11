--!strict
local direction = require("lib/direction")
local luminous = require("lib/luminous")
local tutorial = {}

tutorial.fields = {
    927020080, 927020000, 927020010, 927020050, 927020060,
    927020090, 927020070, 927020071, 927020072, 927020100,
    910141040, 910141000, 910141050, 910141010, 910141020,
    910141060, 910141030,
}

local progressQuest = 25505
local spectralLight = 20041226
local flashBlink = 20041222
local lightOrb = 1352400
local sealTargets = {
    { npc = 2159363, x = 550, y = -310 },
    { npc = 2159364, x = 107, y = -520 },
    { npc = 2159365, x = -195, y = -520 },
    { npc = 2159366, x = -625, y = -310 },
    { npc = 2159367, x = -54, y = -80 },
}

local function record(user: User): Quest
    return user:quest(progressQuest)
end

local function travel(user: User, destination: number)
    record(user):setEx("tuto", tostring(destination))
    direction.finish(user)
    user:warp(destination)
end

local function talk(user: User, lines: { direction.Line })
    user:setDirectionMode(false)
    direction.talk(user, lines)
    user:setDirectionMode(true)
end

local function spawn(user: User, id: number, x: number, y: number): number
    local object = user.field:findNpc(id)
    if object == 0 then
        object = user.field:spawnNpc(id, x, y)
    end
    return object
end

local function removeNpc(user: User, id: number)
    local object = user.field:findNpc(id)
    if object ~= 0 then
        user.field:removeNpc(object)
    end
end

local function begin(user: User, fieldId: number): boolean
    if user.fieldId ~= fieldId then
        return false
    end
    if user.job ~= luminous.job.beginner then
        if user.job == luminous.job.first and record(user):getEx("tuto") == "done" then
            user:warp(luminous.field.home)
        end
        return false
    end
    local checkpoint = tonumber(record(user):getEx("tuto"))
    local savedIndex = checkpoint and table.find(tutorial.fields, checkpoint)
    local currentIndex = table.find(tutorial.fields, fieldId)
    if savedIndex and currentIndex and savedIndex > currentIndex then
        user:warp(checkpoint :: number)
    end
    if user.instanceId == 0 then
        user:createInstance("luminous_tutorial", fieldId)
    end
    record(user):setEx("tuto", tostring(fieldId))
    direction.begin(user, { lock = false })
    user:forcedInput("none")
    return true
end

local function continueScene(user: User, fieldId: number): boolean
    return user.job == luminous.job.beginner and user.fieldId == fieldId
        and record(user):getEx("tuto") == tostring(fieldId)
end

local function movie(user: User, fieldId: number, scene: string, duration: number, destination: number)
    if not begin(user, fieldId) then
        return
    end
    user:setDirectionMode(true)
    user:showReservedEffect(scene, true)
    user:delay(duration)
    travel(user, destination)
end

function tutorial.opening(user: User)
    movie(user, 927020080, "Effect/Direction8.img/lightningTutorial/Scene0", 3300, 927020000)
end

function tutorial.entrance(user: User, step: number)
    if step == 0 then
        if not begin(user, 927020000) then
            return
        end
        talk(user, { { player = true, text = "The final battle is upon us. We must reach the Black Mage before his darkness consumes the world." } })
        direction.walkTo(user, "left")
    elseif not continueScene(user, 927020000) then
        return
    elseif step == 1 then
        local phantom = spawn(user, 2159353, 1210, 10)
        user.field:npcAction(phantom, "summon")
        talk(user, {
            { speaker = 2159353, text = "Still waiting here, Light Warrior? Freud and Mercedes are already ahead of us." },
            { player = true, text = "And you are late again, Phantom. Put our differences aside. We must face him together." },
            { speaker = 2159353, text = "Then stop brooding and keep up. I'll see you inside!" },
        })
        user.field:npcAction(phantom, "teleportation")
        user:delay(840)
        removeNpc(user, 2159353)
        direction.walkTo(user, "left")
    elseif step == 2 then
        spawn(user, 2159354, 128, 10)
        talk(user, { { speaker = 2159354, text = "You go no farther. The light you carry will be extinguished here." } })
        direction.cameraTo(user, -200, 18, 450)
        direction.walkTo(user, "left")
    elseif step == 3 then
        local guwaru = spawn(user, 2159354, 128, 10)
        talk(user, {
            { player = true, text = "Guwaru, you can still turn away from the Black Mage." },
            { speaker = 2159354, text = "I have chosen my path. Prepare yourself!" },
        })
        user.field:npcAction(guwaru, "special")
        user:fieldSound("LuminousTuto/Special1")
        user:delay(1600)
        local magnus = spawn(user, 2159355, 0, 10)
        removeNpc(user, 2159354)
        talk(user, {
            { speaker = 2159355, text = "Thanks for the distraction. Guwaru was in my way." },
            { player = true, text = "Magnus! You betrayed your own ally?" },
        })
        user.field:npcAction(magnus, "barrier")
        user:showDirectionEffect("Skill/2711.img/skill/27111100/prepare", 540, -40, -25)
        user:delay(540)
        user:showDirectionEffect("Skill/2711.img/skill/27111100/keydown", 2000, -40, -25)
        user:fieldSound("LuminousTuto/Use")
        user:delay(2000)
        talk(user, {
            { speaker = 2159355, text = "Save your light for someone else. I have other business." },
            { player = true, text = "There is no time to pursue him. The Black Mage awaits." },
        })
        user.field:npcAction(magnus, "teleportation")
        user:delay(450)
        travel(user, 927020010)
    end
end

function tutorial.corridor(user: User, step: number)
    if step == 0 then
        if not begin(user, 927020010) then
            return
        end
        record(user):setEx("battle", "0")
        direction.balloon(user, "Effect/Direction8.img/effect/tuto/BalloonMsg0/2", 4000)
        user:setDirectionMode(true)
        direction.walkTo(user, "right")
    elseif not continueScene(user, 927020010) then
        return
    elseif step == 1 then
        user:teachSkill(spectralLight, 1, 1)
        user:setFuncKeySkill(spectralLight, 29)
        talk(user, { { player = true, text = "The Black Mage's servants are blocking the corridor. Hold Ctrl to sweep them away with Spectral Light, then use the portal at the far right." } })
        if record(user):getEx("battle") ~= "1" then
            for index = 1, 15 do
                user.field:spawnMobs(9300529, 100 + (index - 1) * 80, 69)
            end
            for index = 1, 7 do
                user.field:spawnMobs(9300530, 150 + (index - 1) * 100, 69)
            end
            record(user):setEx("battle", "1")
        end
        user:screenEffect("lightning/screenMsg/0")
        direction.finish(user)
    elseif step == 2 then
        user:message("Defeat the Void Priests, then continue through the portal on the right.")
    end
end

function tutorial.leaveCorridor(user: User)
    if not continueScene(user, 927020010) then
        return
    end
    if record(user):getEx("battle") ~= "1" or user.field:mobCount() > 0 then
        user:message("Defeat the Black Mage's servants before proceeding.")
        return
    end
    user:resetFuncKey(spectralLight)
    user:removeSkill(spectralLight)
    travel(user, 927020050)
end

function tutorial.aran(user: User, step: number)
    if step == 0 then
        if not begin(user, 927020050) then
            return
        end
        local aran = spawn(user, 2159356, 1500, 50)
        local first = spawn(user, 2159360, 1350, 50)
        local second = spawn(user, 2159361, 1300, 50)
        user:setDirectionMode(true)
        user.field:npcAction(aran, "attack")
        user:fieldSound("LuminousTuto/Use2")
        user:delay(450)
        user.field:npcAction(first, "hit")
        user.field:npcAction(second, "hit")
        user:delay(900)
        user.field:npcAction(first, "die")
        user.field:npcAction(second, "die")
        user:delay(1200)
        removeNpc(user, 2159360)
        removeNpc(user, 2159361)
        direction.walkTo(user, "right")
    elseif not continueScene(user, 927020050) then
        return
    elseif step == 1 then
        talk(user, {
            { speaker = 2159356, text = "There you are! Mercedes and Freud went ahead. Don't let them face the Black Mage alone." },
            { player = true, text = "Aran, you are wounded. Can you hold this passage?" },
            { speaker = 2159356, text = "These scratches won't stop me. I'll keep the reinforcements away. Go!" },
        })
        direction.walkTo(user, "right")
    elseif step == 2 then
        direction.balloon(user, "Effect/Direction8.img/effect/tuto/BalloonMsg0/7", 2500)
        user:delay(1500)
        travel(user, 927020060)
    end
end

function tutorial.antechamber(user: User, step: number)
    if step == 0 then
        if not begin(user, 927020060) then
            return
        end
        talk(user, { { player = true, text = "Freud and Mercedes are inside. I can feel the darkness pressing against this door." } })
        direction.walkTo(user, "right")
    elseif step == 1 and continueScene(user, 927020060) then
        user:showReservedEffect("Effect/Direction8.img/lightningTutorial2/Scene2", true)
        user:delay(1000)
        travel(user, 927020090)
    end
end

function tutorial.blackMageReveal(user: User)
    movie(user, 927020090, "Effect/Direction8.img/lightningTutorial/Scene1", 9000, 927020070)
end

function tutorial.freud(user: User, step: number)
    if step == 0 then
        if not begin(user, 927020070) then
            return
        end
        spawn(user, 2159357, 300, -80)
        user:setDirectionMode(true)
        direction.cameraTo(user, 0, -500, 300)
        user:screenEffect("lightning/screenMsg/2")
        user:fieldSound("Voice.img/DarkMage/0")
        user:delay(3000)
        direction.cameraHome(user, 180)
        direction.walkTo(user, "right")
    elseif step == 1 and continueScene(user, 927020070) then
        talk(user, {
            { player = true, text = "Freud! What happened to Mercedes?" },
            { speaker = 2159357, text = "She is alive, but we cannot defeat him like this. We must use the sealing spell." },
            { player = true, text = "Tell me what to do." },
            { speaker = 2159357, text = "I have prepared five seals. Activate them while I hold time still. Then draw out the Black Mage's power with your light." },
            { speaker = 2159357, text = "Use Flash Blink to reach the lights on the platforms. The last seal appears when the other four are ready." },
        })
        travel(user, 927020071)
    end
end

local function showSeal(user: User, index: number, active: boolean)
    local target = sealTargets[index]
    local object = spawn(user, target.npc, target.x, target.y)
    if active then
        user.field:npcAction(object, "condition1")
    else
        user.field:spawnMobs(9300535, target.x, target.y + 12)
    end
end

function tutorial.seals(user: User)
    if not begin(user, 927020071) then
        return
    end
    if user.level < 2 then
        user:gainExp(user:expToLevel(2))
    end
    user:teachSkill(flashBlink, 1, 1)
    user:setFuncKeySkill(flashBlink, 42)
    user:gainMp(user.maxMp)
    local mask = math.clamp(tonumber(record(user):getEx("seal")) or 0, 0, 31)
    if mask == 31 then
        travel(user, 927020072)
    end
    for index = 1, 4 do
        showSeal(user, index, bit32.band(mask, bit32.lshift(1, index - 1)) ~= 0)
    end
    if bit32.band(mask, 15) == 15 then
        showSeal(user, 5, false)
    end
    talk(user, { { player = true, text = "Time has stopped. Press Shift to use Flash Blink and reach the four lights on the upper platforms, then activate the final seal below the staircase." } })
    user:screenEffect("lightning/screenMsg/5")
    direction.finish(user)
end

function tutorial.activateSeal(user: User, index: number)
    if not continueScene(user, 927020071) or index < 0 or index > 4 then
        return
    end
    local progress = record(user)
    local mask = math.clamp(tonumber(progress:getEx("seal")) or 0, 0, 31)
    if index == 4 and bit32.band(mask, 15) ~= 15 then
        user:message("Activate the four upper seals first.")
        return
    end
    local bit = bit32.lshift(1, index)
    if bit32.band(mask, bit) ~= 0 then
        return
    end
    mask = bit32.bor(mask, bit)
    progress:setEx("seal", tostring(mask))
    showSeal(user, index + 1, true)
    user:gainMp(user.maxMp)
    user:screenEffect("lightning/screenMsg/6")
    if mask == 31 then
        travel(user, 927020072)
    elseif bit32.band(mask, 15) == 15 then
        showSeal(user, 5, false)
        user:message("The final seal has appeared below the central staircase.")
    end
end

function tutorial.sealing(user: User)
    if not begin(user, 927020072) then
        return
    end
    if record(user):getEx("seal") ~= "31" then
        record(user):setEx("tuto", "927020071")
        direction.finish(user)
        user:warp(927020071)
    end
    spawn(user, 2159357, 300, -80)
    talk(user, {
        { player = true, text = "All five seals are ready." },
        { speaker = 2159357, text = "Now strike with your light! His own power will close the seal around him." },
        { player = true, text = "Black Mage! Your reign ends here!" },
    })
    direction.cameraTo(user, 0, -500, 300)
    user:screenEffect("lightning/screenMsg/3")
    user:fieldSound("Voice.img/DarkMage/1")
    user:delay(3000)
    user:screenEffect("demonSlayer/whiteOut")
    user:delay(2500)
    travel(user, 927020100)
end

function tutorial.finalBattle(user: User)
    if not begin(user, 927020100) then
        return
    end
    user:setDirectionMode(true)
    user:playVideo("Luminous.avi")
    travel(user, 910141040)
end

function tutorial.memories(user: User)
    movie(user, 910141040, "Effect/Direction8.img/lightningTutorial/Scene2", 7200, 910141000)
end

function tutorial.forest(user: User)
    if not begin(user, 910141000) then
        return
    end
    local lania = spawn(user, 1032200, 800, -40)
    user:showReservedEffect("Effect/Direction8.img/lightningTutorial2/Scene0", true)
    user.field:npcMove(lania, "left", 600, 100)
    user:delay(1500)
    talk(user, {
        { speaker = 1032200, text = "You're awake! I found you in the woods. I'm Lania. Can you stand?" },
        { player = true, text = "Where am I? What became of the Black Mage?" },
        { speaker = 1032200, text = "This is the forest near Ellinia. The Black Mage is from a story about heroes hundreds of years ago." },
        { player = true, text = "Hundreds of years... Then the seal held. Everything I knew is gone." },
        { speaker = 1032200, text = "Come home with me. Penny and I will help you. You shouldn't be alone out here." },
        { player = true, text = "Thank you, Lania. Perhaps there is still a place for me in this world." },
    })
    user.field:npcMove(lania, "right", 600, 100)
    user:delay(1000)
    travel(user, 910141050)
end

function tutorial.happyDays(user: User)
    movie(user, 910141050, "Effect/Direction8.img/lightningTutorial2/Scene1", 11000, 910141010)
end

function tutorial.home(user: User, step: number)
    if step == 0 then
        if not begin(user, 910141010) then
            return
        end
        local lania = spawn(user, 1032201, 230, -130)
        spawn(user, 1032202, 234, -400)
        user:screenEffect("lightning/screenMsg/1")
        talk(user, {
            { speaker = 1032201, text = "Remember the milk, food, and red and white thread. Winter will be here soon!" },
            { player = true, text = "I remember. Forgive me, these headaches have made it hard to concentrate." },
            { speaker = 1032202, text = "And don't forget my fish! A talking cat still needs her supper." },
            { speaker = 1032201, text = "I'll walk you outside, Luminous. Some fresh air might help." },
        })
        user.field:npcMove(lania, "left", 400, 100)
        direction.walkTo(user, "left")
    elseif step == 1 and continueScene(user, 910141010) then
        travel(user, 910141020)
    end
end

function tutorial.yard(user: User, step: number)
    if step == 0 then
        if not begin(user, 910141020) then
            return
        end
        local lania = spawn(user, 1032201, 340, 0)
        talk(user, {
            { speaker = 1032201, text = "It's a beautiful day. Let's have a picnic when you return." },
            { player = true, text = "I would like that. I'll bring something for us to cook together." },
            { player = true, text = "Why does my chest feel so tight? This darkness... I thought it was only a dream." },
        })
        user.field:npcMove(lania, "left", 400, 100)
        direction.walkTo(user, "left")
    elseif step == 1 and continueScene(user, 910141020) then
        talk(user, {
            { player = true, text = "Lania, stay back! Something is wrong!" },
            { speaker = 1032201, text = "Luminous? What's happening to you?" },
        })
        user:showDirectionEffect("Effect/Direction8.img/effect/tuto/floodEffect/0", 5400, 0, 20)
        user:showReservedEffect("Effect/Direction8.img/lightningTutorial2/Scene2", true)
        user:changeBgm("Bgm26/Flood")
        user:delay(2500)
        user:showDirectionEffect("Effect/Direction8.img/effect/tuto/floodEffect/1", 2000, 0, 0)
        user:showDirectionEffect("Effect/Direction8.img/effect/tuto/floodEffect/2", 2000, 0, 0)
        user:delay(2000)
        travel(user, 910141060)
    end
end

function tutorial.frenzy(user: User)
    movie(user, 910141060, "Effect/Direction8.img/lightningTutorial2/Scene4", 10000, 910141030)
end

function tutorial.finishTutorial(user: User)
    local progress = record(user)
    if user.fieldId ~= 910141030 or user.job ~= luminous.job.beginner
        or progress:getEx("ready") ~= "1" then
        return
    end
    local npc = user:speaker(0)
    user:setDirectionMode(false)
    if not user:isWearing(lightOrb) and not user:hasItem(lightOrb) then
        if not user:canExchange({ [lightOrb] = 1 }) then
            direction.finish(user)
            npc:sayOk("Make one slot in your Equip inventory, then speak to Lania again. You will need a Light Orb for the journey ahead.")
            return
        end
        if not user:wearNewEquip(lightOrb) and not user:exchange({ [lightOrb] = 1 }) then
            direction.finish(user)
            return
        end
    end
    if user.level < 10 then
        user:gainExp(user:expToLevel(10))
    end
    progress:setEx("route", "1")
    if not user:setJob(luminous.job.first) then
        direction.finish(user)
        return
    end
    user:resetForcedStat()
    user:resetFuncKey(spectralLight)
    user:removeSkill(spectralLight)
    user:gainHp(user.maxHp)
    user:gainMp(user.maxMp)
    progress:setEx("tuto", "done")
    direction.finish(user)
    user:warp(luminous.field.home)
end

function tutorial.aftermath(user: User, step: number)
    if step == 0 then
        if not begin(user, 910141030) then
            return
        end
        spawn(user, 1032203, 0, 0)
        talk(user, {
            { player = true, text = "What have I done? Lania... our home... The Black Mage's darkness was inside me all this time." },
            { player = true, text = "I cannot let it take control again. I must understand this power before I harm anyone else." },
        })
        direction.walkTo(user, "right")
    elseif not continueScene(user, 910141030) then
        return
    elseif step == 1 then
        talk(user, { { player = true, text = "Lania is still breathing. I will find a way to save her. Running from the darkness will not make it disappear." } })
        direction.walkTo(user, "left")
    elseif step == 2 then
        talk(user, { { player = true, text = "I will master both the light and the darkness. The Black Mage will not decide my fate." } })
        record(user):setEx("ready", "1")
        tutorial.finishTutorial(user)
    end
end

return tutorial
