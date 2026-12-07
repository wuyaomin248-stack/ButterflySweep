"""Execute the actual embedded Lua chunk with an independent game-boundary fixture."""
from pathlib import Path
from lupa import LuaRuntime

ROOT = Path(__file__).resolve().parent.parent
SCRIPT = (ROOT / 'damage.lua').read_text(encoding='utf-8')
FIXTURE = r'''
B={}
local alive,normal=10,17
B.EEntityAliveState={Alive=alive};B.EMonsterSpecialType={Normal=normal}
md={entityId=9001,OnMount=false,aliveState=alive,GetPosition=function()return{x=0,y=0,z=0}end}
d={entityId=10,configId=310014,objIndex=1,version=1,UUID='fixture-uuid-1',IsWorldMonster=true,
 active=true,isWaitDelete=false,IsFlash=false,SpecialTypeParam=normal,SpecialParam=0,ColorfulId=0,
 aliveState=alive,aliveProperty={hp=250},GetPosition=function()return{x=10,y=0,z=0}end}
d.BelongUnit={IsAlive=function()return true end,IsDeadBySyncData=function()return syncDead end}
function handle(data)return{IsValid=function()return true end,entity={data=data}}end
me=handle(md);target=handle(d)
executed,freed,created=0,0,0
local pets={Count=0}
B.EntityManager={ControllingHeroEntity=me,MainPlayer=me,GetAllLocalPets=function()return pets end,
 GetEntity=function(id)assert(id==10)return target end,IsEntityDead=function(id)return id==10 and dead or false end}
B.PetData={IsInstanceOfType=function(self,p)return p.isPet==true end}
B.SkillSourceStruct={s_default={source='current'}}
B.SkillConfigManager={GetElement=function(id)assert(id==705283724)return{isValid=not badConfig}end}
B.BattleConfigManager={elementFormulaConfig={GetId=function(self,id)assert(id==104)return{}end}}
B.AddElementStruct={DEFAULT={collisionInfo={}}}
B.FormulaUtility={Calculate=function()return 100 end}
B.DamageElement={}
B.DamageElement.new=function()
 created=created+1
 local e={functionParams={Count=1,[0]=100}}
 function e:SetExecutor(a,t,s,o)assert(a==me and t==target and s==me and o==nil)end
 function e:Parse(config,source,verify)
  assert(source==B.SkillSourceStruct.s_default and verify.skillVerifyType==7)
  if parseError then error('parse_fault') end
  self.verification=verify
 end
 function e:SetCurrentCollisionInfo(info)assert(info==B.AddElementStruct.DEFAULT.collisionInfo)end
 return e
end
function target.entity:Execute(e)
 assert(e.isRemote==false and e.RemoveWhenSwitchClient==false and e.uniqueId==0 and e.parentUniqueId==0)
 assert(e.numberLayers==1 and e.functionParams[0]==100)
 assert(e.verification.opTime==1000+executed)
 executed=executed+1
 if mutation=='special' then d.IsFlash=true end
 if mutation=='version' then d.version=d.version+1 end
 if not noDamage then d.aliveProperty.hp=d.aliveProperty.hp-100 end
end
CS={Lens={Gameplay={Modules={BigWorld=B},Utility={MyFloatUtility={GetFloat=function(v)return v.value end}}},
 Framework={ClassManager={Get=function(t)return B.DamageElement.new()end,Free=function(e)freed=freed+1 end}}},
 CustomBattleVerifyInfo=function()return{}end,Protocal={Cs={SkillVerifyType={SkillVerifyTypeGM=7}}},
 Azur={Gameplay={Core={Misc={TimeUtility={NowMillisecond=1000}}},
   Table={TDEnemyTable={GetData=function(id)
    -- The shipped XLua TDEnemy wrapper exposes petId, not GetBasePetId.
    return {petId=badPetMapping and 1 or (id==310002 and 500046 or 500043)}
   end}}}}}
typeof=function(t)return t end
function add_pet(active,present)
 pets.Count=1;pets[0]=handle({isPet=true,active=active,isWaitDelete=false,IsPresent=function()return present~=false end})
end
'''

def run(setup=''):
    lua=LuaRuntime(unpack_returned_tuples=True)
    lua.execute(FIXTURE)
    lua.execute(setup)
    prefix='local targetId,configId,poolIndex,targetVersion,actorId,radius=10,310014,1,1,9001,60\nlocal expectedPetId=500043\n'
    output=lua.execute(prefix+SCRIPT)
    return output,lua.globals()

out,g=run()
assert out=='ok|3' and g.executed==3 and g.created==3 and g.freed==0,(out,g.executed)
assert g.d.aliveProperty.hp==-50
for setup in [
    'md.OnMount=true', 'add_pet(true)', 'd.IsFlash=true', 'd.IsFlash=nil', 'd.SpecialTypeParam=2',
    'd.SpecialParam=1', 'd.ColorfulId=1', 'd.configId=999', 'd.version=2',
    'd.objIndex=2', 'd.IsWorldMonster=false', 'badConfig=true', 'badPetMapping=true',
    'd.GetPosition=function()return{x=61,y=0,z=0}end', 'md.entityId=99',
]:
    out,g=run(setup)
    assert out.startswith('error|') and g.executed==0,(setup,out,g.executed)
for setup in ['dead=true','syncDead=true','d.active=false','d.isWaitDelete=true','d.aliveProperty.hp=0']:
    out,g=run(setup)
    assert out=='ok|0' and g.executed==0,(setup,out)
out,g=run('add_pet(false)');assert out=='ok|3' and g.executed==3
out,g=run('add_pet(true,false)');assert out=='ok|3' and g.executed==3
out,g=run('add_pet(true);B.EntityManager.GetAllLocalPets()[0].entity.data.IsPresent=function()return nil end')
assert out.startswith('error|') and g.executed==0
out,g=run('noDamage=true;d.aliveProperty.hp=100000');assert out=='ok|8' and g.executed==8
out,g=run('parseError=true');assert out.startswith('error|') and g.executed==0 and g.freed==1
for mutation in ['special','version']:
    out,g=run(f"mutation='{mutation}'")
    assert out.startswith('error|') and g.executed==1,(mutation,out)
print('PASS: actual Lua: 28 cases; unchanged coefficients, 3-hit HP finish, 8-hit bound, recalled cached pets, unknown presence blocked, dead/retired skips, pooled-object cleanup and between-hit mutations')
