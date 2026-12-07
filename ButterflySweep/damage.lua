-- SPDX-License-Identifier: AGPL-3.0-only
-- Damage execution adapted from CabbirdAP/Kibo src/lua/aura.lua at
-- 095388b718a8bdafca5f0182dd1bbdde5a2e4f95 (2026-12-03).
-- The C caller supplies only the already-scanned individual and its lifetime.
-- No global aura, scan loop, timer, hook, or changes to damage coefficients.
local ok, value = pcall(function()
    local BW = CS.Lens.Gameplay.Modules.BigWorld
    local EM = BW.EntityManager
    local MFU = CS.Lens.Gameplay.Utility.MyFloatUtility
    local normal = BW.EMonsterSpecialType.Normal
    local enemy = CS.Azur.Gameplay.Table.TDEnemyTable.GetData(configId)
    -- TDEnemy's shipped XLua wrapper exposes petId; GetBasePetId is C#-only.
    assert(enemy and tonumber(enemy.petId) == expectedPetId, "species_mapping_changed")
    local function entity(h)
        if not h or not h:IsValid() then return nil end
        local e = h.entity
        return e and e.data or nil
    end
    local me = EM.ControllingHeroEntity
    local md = entity(me)
    if not md then me = EM.MainPlayer; md = entity(me) end
    assert(md and tonumber(md.entityId) == actorId, "actor_changed")
    assert(not md.OnMount and md.aliveState == BW.EEntityAliveState.Alive and not EM.IsEntityDead(actorId), "dismount_or_invalid_actor")
    -- A local mount can remain cached after dismounting; active PetData is distinct.
    local pets = assert(EM.GetAllLocalPets(), "local_pets_unavailable")
    local petType = typeof(BW.PetData)
    assert(pets.Count >= 0 and pets.Count <= 256, "local_pet_count")
    for i = 0, pets.Count - 1 do
        local pd = entity(pets[i])
        if pd and petType:IsInstanceOfType(pd) and pd.active and not pd.isWaitDelete then
            assert(pd:IsPresent() == false, "recall_local_pets")
        end
    end
    local target = EM.GetEntity(targetId)
    local first = assert(entity(target), "target_missing")
    assert(tonumber(first.configId) == configId, "species_changed")
    assert(tonumber(first.objIndex) == poolIndex and tonumber(first.version) == targetVersion, "lifetime_changed")
    local lifetime = tostring(first.UUID)
    local origin = assert(md:GetPosition(), "player_position")
    local function candidate(h)
        local d = entity(h)
        if not d then return nil end
        assert(tonumber(d.entityId) == targetId and tonumber(d.configId) == configId
            and tonumber(d.objIndex) == poolIndex and tonumber(d.version) == targetVersion
            and tostring(d.UUID) == lifetime, "lifetime_changed")
        assert(d.IsWorldMonster, "not_world_target")
        if not d.active or d.isWaitDelete then return nil end
        assert(d.IsFlash == false and d.SpecialTypeParam == normal
            and tonumber(d.SpecialParam) == 0 and tonumber(d.ColorfulId) == 0, "special_or_unknown_target")
        local p = assert(d:GetPosition(), "target_position")
        local dist2 = (origin.x-p.x)^2+(origin.y-p.y)^2+(origin.z-p.z)^2
        assert(dist2 == dist2 and dist2 <= radius*radius, "outside_radius")
        if d.aliveState ~= BW.EEntityAliveState.Alive or EM.IsEntityDead(targetId) then return nil end
        local unit = d.BelongUnit
        assert(unit, "target_unit_missing")
        if not unit:IsAlive() or unit:IsDeadBySyncData() then return nil end
        return d
    end
    local function number(v)
        if type(v) == "number" then return v end
        local n = MFU.GetFloat(v)
        assert(type(n) == "number" and n == n and n ~= math.huge and n ~= -math.huge, "invalid_hp")
        return n
    end
    local config = BW.SkillConfigManager.GetElement(705283724)
    assert(config and config.isValid, "damage_config_unavailable")
    local pool = CS.Lens.Framework.ClassManager
    local damageType = typeof(BW.DamageElement)
    local formula = BW.BattleConfigManager.elementFormulaConfig:GetId(104)
    local collision = BW.AddElementStruct.DEFAULT.collisionInfo
    local source = BW.SkillSourceStruct.s_default
    local hit, limit = 0, 8
    for i = 1, 8 do
        if i > limit then break end
        target = EM.GetEntity(targetId)
        local d = candidate(target)
        if not d then break end
        local hp = number(assert(d.aliveProperty, "target_hp_missing").hp)
        if hp <= 0 then break end
        local element = assert(pool.Get(damageType), "damage_pool_empty")
        local handedOff = false
        local hitOk, hitError = pcall(function()
            element.isRemote = false
            element.RemoveWhenSwitchClient = false
            element.uniqueId = 0
            element.parentUniqueId = 0
            element:SetExecutor(me, target, me, nil)
            local verify = CS.CustomBattleVerifyInfo()
            verify.skillVerifyType = CS.Protocal.Cs.SkillVerifyType.SkillVerifyTypeGM
            verify.opTime = math.floor(CS.Azur.Gameplay.Core.Misc.TimeUtility.NowMillisecond) + i - 1
            element:Parse(config, source, verify)
            element.numberLayers = 1
            element:SetCurrentCollisionInfo(collision)
            if i == 1 and formula and element.functionParams and element.functionParams.Count > 0 then
                local base = number(BW.FormulaUtility.Calculate(formula, element, element.functionParams, md, d, md))
                if base > 0 then limit = math.min(8, math.max(1, math.ceil((hp+1)/base))) end
            end
            handedOff = true
            target.entity:Execute(element)
            hit = hit + 1
        end)
        if not handedOff then pool.Free(element) end
        assert(hitOk, hitError)
    end
    return "ok|" .. tostring(hit)
end)
if ok then return value end
return "error|" .. tostring(value):gsub("[\r\n]", " ")
