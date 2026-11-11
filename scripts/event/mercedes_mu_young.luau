return {
    fields = { 105040300 },
    returnField = 105040300,
    timeLimit = 1200,
    onEnter = function(instance: Instance, user: User, fieldId: number)
        if instance.state.spawned == nil and user:quest(24079).state == 1 then
            instance.state.spawned = true
            instance:spawnMobs(fieldId, 9300431, -200, -70)
            user:message("Mu Young: So you are Mercedes. Show me whether the legends are true!")
        end
    end,
    onMobDie = function(instance: Instance, templateId: number, fieldId: number, killerId: number, mobId: number)
        if templateId == 9300431 then instance:setTimer("return", 3) end
    end,
    onTimer = function(instance: Instance, name: string)
        if name == "return" then instance:finish() end
    end,
}
