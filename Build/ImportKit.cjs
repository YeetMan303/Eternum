const fs=require('node:fs'),path=require('node:path');
const root='E:/Unreal Projects/LyraCity/Content',hero='Characters/Heroes/Mannequin/',anim=hero+'Animations/';
let q=[hero+'Meshes/SKM_Manny',...['01_Red','02_Red','01_Blue','02_Blue'].map(x=>hero+'Materials/Instances/Manny/MI_Manny_'+x)];
for(let k of ['Rifle','Pistol','Shotgun']){
 q.push('Weapons/'+k+'/Mesh/'+(k==='Shotgun'?'SKM_':'SK_')+k);
 q.push('Weapons/'+k+'/Animations/Weap_'+k+'_Reload');
 for(let x of ['Idle_ADS','Idle_Hipfire','Jog_Fwd','Jog_Left','Jog_Right','Jog_Bwd','Crouch_Idle','Crouch_Walk_Fwd','Jump_Fall_Loop'])q.push(anim+'Locomotion/'+k+'/MM_'+k+'_'+x);
 for(let x of ['Melee','GrenadeToss','Reload','Equip'])q.push(anim+'Actions/MM_'+k+'_'+x);
}
let seen=new Set(),total=0;
for(let n of q){
 if(seen.has(n)||n.includes('..')||!n.match(/^(Characters\/Heroes\/Mannequin\/|Weapons\/|Environments\/.*Material|Effects\/.*Material|System\/.*Material)/))continue;
 seen.add(n);
 let source=root+'/'+n+'.uasset',out='Content/'+n+'.uasset';
 if(!fs.existsSync(source)){console.log('Missing',n);continue;}
 fs.mkdirSync(path.dirname(out),{recursive:true});
 if(!fs.existsSync(out))fs.copyFileSync(source,out);
 let b=fs.readFileSync(out);total+=b.length;
 for(let m of b.toString('latin1').matchAll(/\/Game\/([\w/]+)/g)){
 let v=m[1];if(seen.has(v)||v.includes('AnimModifiers/')||v.includes('ABP_')&&!v.includes('PostProcess')||v.includes('Animations/')&&!q.includes(v))continue;
 if(!v.startsWith('Characters/Heroes/Mannequin/')&&!v.startsWith('Weapons/')) console.log('Additional',v);
 q.push(v);
 }
 if(seen.size>260)break;
}
console.log('Scanned',seen.size,Math.round(total/1048576),'MB');
