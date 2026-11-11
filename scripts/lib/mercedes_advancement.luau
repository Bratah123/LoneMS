local mercedes = require("lib/mercedes")
local advancement = {}

function advancement.advance(npc: Npc, user: User, quest: Quest, fromJob: number, toJob: number, level: number, medal: number)
    if user.job ~= fromJob or user.level < level or quest.state == 2 then
        npc:sayOk("Your next advancement is not ready yet.")
        return
    end
    local gifts = {}
    if medal ~= 0 and not user:hasItem(medal) then
        gifts[medal] = 1
    end
    if not user:canExchange(gifts) then
        npc:sayOk("Please make room in your Equip inventory for your medal.")
        return
    end
    if not npc:askYesNo("Your strength is returning, deary. Are you ready to recover the next part of your power and lead the Elves forward?") then
        return
    end
    if quest.state == 0 and not quest:forceStart(mercedes.npc.spirit) then
        return
    end
    if not quest:forceComplete(mercedes.npc.spirit) then
        return
    end
    user:setJob(toJob)
    if next(gifts) ~= nil then
        user:exchange(gifts)
    end
    npc:sayOk("There you are! Your skills are returning. I will come to you when you are ready for your next advancement.")
end

function advancement.spirit(npc: Npc, user: User)
    if not mercedes.isMercedes(user) then
        npc:sayOk("I watch over the Elves and their monarch.")
        return
    end
    local second = user:quest(24011)
    if user.job == mercedes.job.first and user.level >= 30 then
        local opening = user:quest(24010)
        if opening.state == 0 then opening:start(npc.id) end
        if opening.state == 1 then opening:complete(npc.id) end
        if opening.state == 2 then
            advancement.advance(npc, user, second, 2300, 2310, 30, mercedes.medal.second)
            return
        end
    elseif user.job == mercedes.job.second and user.level >= 60 then
        advancement.advance(npc, user, user:quest(24012), 2310, 2311, 60, 0)
        return
    elseif user.job == mercedes.job.third and user.level >= 100 then
        advancement.advance(npc, user, user:quest(24013), 2311, 2312, 100, 0)
        return
    end
    local hero = user:quest(24020)
    if hero.state == 1 and hero:canComplete(npc.id) then
        advancement.hero(npc, user, hero)
        return
    end
    if mercedes.talkQuest(npc, user, { 24014, 24015, 24020 }) then return end
    npc:sayOk("Keep training, deary. Your people are counting on you.")
end

function advancement.harp(npc: Npc, user: User)
    if not mercedes.isMercedes(user) or user.job == mercedes.job.beginner then
        npc:sayOk("Only the awakened monarch can call the Great Spirit.")
        return
    end
    if npc:askYesNo("Play the Elf's Harp and meet the Great Spirit?") then
        user:warp(mercedes.field.spirit)
    end
end

function advancement.mount(npc: Npc, user: User, quest: Quest)
    if not mercedes.isMercedes(user) or not quest:canComplete() then return end
    if not user:exchange({ [4032977] = -1 }) then return end
    if not quest:forceComplete() then
        user:exchange({ [4032977] = 1 })
        return
    end
    user:teachSkill(20021160, 1)
    npc:sayOk("Sylvidia recognizes you as the monarch. You can now ride together.")
end

function advancement.hero(npc: Npc, user: User, quest: Quest)
    if not mercedes.isMercedes(user) or user.level < 200 or not quest:canComplete() then return end
    local gifts = { [mercedes.medal.hero] = 1 }
    if not user:canExchange(gifts) then
        npc:sayOk("Make room in your Equip inventory for your medal.")
        return
    end
    if not quest:complete() then return end
    user:exchange(gifts)
    user:teachSkill(20021005, 1)
    user:removeSkill(20021160)
    user:teachSkill(20021161, 1)
    npc:sayOk("The battle is not over, but your people have their hero once more.")
end

return advancement
