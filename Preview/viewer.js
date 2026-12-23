import {inkFS} from './ink.js';
let visiting=null,beam,carRim;
let post,postCamera,buffer,uniforms,ink=true,tris=0,kitIndex=0,kitAz=-.57,kitEl=.26,kitZoom=1,kits,studio;
function makeInk(){
 const hdr=renderer.extensions.has('EXT_color_buffer_float');
 buffer=new T.WebGLRenderTarget(1,1,{type:hdr?T.HalfFloatType:T.UnsignedByteType,minFilter:T.NearestFilter,magFilter:T.NearestFilter,depthTexture:new T.DepthTexture(1,1,T.UnsignedIntType)});
 post=new T.Scene();postCamera=new T.OrthographicCamera(-1,1,1,-1,0,1);
 uniforms={imageTex:{value:buffer.texture},depthTex:{value:buffer.depthTexture},texel:{value:new T.Vector2()},logExtent:{value:Math.log2(cam.far+1)},strength:{value:1}};
 const quad=new T.Mesh(new T.PlaneGeometry(2,2),new T.ShaderMaterial({uniforms,vertexShader:'varying vec2 vUV;void main(){vUV=uv;gl_Position=vec4(position.xy,0.,1.);}',fragmentShader:inkFS,depthTest:false,depthWrite:false}));
 quad.frustumCulled=false;post.add(quad)
}
function fitInk(){
 const w=c.width,h=c.height;buffer.setSize(w,h);
 uniforms.texel.value.set(1.15/w,1.15/h)
}
function paint(){
 uniforms.strength.value=+ink;
 renderer.setRenderTarget(buffer);renderer.render(scene,cam);
 tris=renderer.info.render.triangles;
 renderer.setRenderTarget(null);renderer.render(post,postCamera)
}
function buildKits(mats){
 kits=cfg.modules.map(v=>batchScene(Uint8Array.from(atob(v),n=>n.charCodeAt(0)).buffer,mats,true));
 delete cfg.modules;
 studio=new T.Mesh(new T.PlaneGeometry(5200,5200),new T.MeshLambertMaterial({color:0xe5dfc8}));
 studio.rotation.x=-Math.PI/2;studio.position.y=-.06;studio.receiveShadow=true;
 scene.add(studio)
}
function selectKit(i){
 kitIndex=i;kitZoom=1;shadowX=1e6;
 let a=cfg.catalog[i];
 el('kitname').textContent=a.name;
 el('kitlabel').textContent=a.code+'　 /　 '+a.example_levels+' ЭТ.　 /　 '+a.buildings+' НА КАРТЕ';
 el('details').textContent=a.detail;
 for(let [j,button] of Array.from(el('numbers').children).entries())button.classList.toggle('on',i===j);
 for(let [j,k] of kits.entries())k.visible=p.mode==='kit'&&i===j
}
function kitVisibility(){
 let on=p.mode==='kit';
 document.body.classList.toggle('study',on);
 skybox.visible=root.visible=!on;studio.visible=on;
 scene.userData.lights.visible=!on&&time!==0;
 scene.background=on?new T.Color(0xf5e4be):null;
 if(on){goal.visible=false;drops.visible=false;scene.fog.density=0}
 for(let [j,k] of kits.entries())k.visible=on&&j===kitIndex
}
function kitView(plate=false){
 const a=cfg.catalog[kitIndex];
 const H=a.height+4.8, W=Math.hypot(a.width,a.depth)+2.8;
 const s=Math.sin(kitEl),co=Math.cos(kitEl);
 const depth=Math.abs(a.width*Math.sin(kitAz))+Math.abs(a.depth*Math.cos(kitAz));
 const long=Math.max(H*co+depth*Math.abs(s),W/cam.aspect);
 const dist=long*kitZoom*(plate?1.13:mobile?1.58:1.3)/(2*Math.tan(rad(cam.fov/2)))+depth*.24;
 const h=a.height*.505+1;
 const center=new V(0,h,0);
 if(!plate&&mobile)center.y+=H*.06;
 cam.position.set(Math.sin(kitAz)*dist*co,h+dist*s,Math.cos(kitAz)*dist*co);
 cam.lookAt(center);updateSun(0,0,65)
}
import * as T from 'three';
import {RoundedBoxGeometry} from 'three/examples/jsm/geometries/RoundedBoxGeometry.js';
const nightLevel={value:0}, lamps=[],wheels=[];
const el=id=>document.getElementById(id), V=T.Vector3, TAU=Math.PI*2, clamp=T.MathUtils.clamp,rad=T.MathUtils.degToRad;
const {places,points,stops}=cfg.route, border=cfg.bound, c=el('screen'),mini=el('mini'),ctx=mini.getContext('2d');
const keys=new Set(),fresh={x:places[0][1],z:places[0][2],a:rad(-89),speed:0,mode:'sky',tour:false,d:0,next:1,look:0};
let p={...fresh},target=new V(120,5,85),az=-.36,elev=.77,zoom=1270,scale=1,time=0,rain=false,markers=true,drag,last=0,focus=0,stuck=false;
let scene,cam,renderer,sun,skybox,light,car,walk,goal,grid,track,asphalt,water,glow,drops,roadline,outline,mobile,root,player;
const dist=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1]), cum=[0];
for(let i=1;i<points.length;i++)cum.push(cum[i-1]+dist(points[i],points[i-1]));
function sample(d){
 d=clamp(d,0,cum.at(-1));let i=1;while(d>cum[i])i++;
 const a=points[i-1],b=points[i],t=(d-cum[i-1])/(cum[i]-cum[i-1]);return [a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];
}
function mask(x,z){let i=Math.floor((x+1312)/.75),j=Math.floor((z+1412)/.75);return i<0||j<0||i>=4032||j>=4032?32768:grid[j*4032+i]}
function height(x,z){return ((mask(x,z)&4095)-512)*.01}
function valid(x,z){
 if(mask(x,z)&57344)return false;
 let inside=false;
 for(let i=0,j=border.length-1;i<border.length;j=i++){
 const [ax,az]=border[i],[bx,bz]=border[j];if((az>z)!=(bz>z)&&x<(bx-ax)*(z-az)/(bz-az)+ax)inside=!inside}
 return inside
}
const palette=Array.from({length:256},(_,i)=>Math.pow(i/255,2.2));
function batchScene(data,materials,kit=false){
 const dv=new DataView(data), groups=new Map(), shapes=[new T.BoxGeometry(),new T.CylinderGeometry(.5,.5,1,6),new T.IcosahedronGeometry(.545,0)];
 const u=(i)=>dv.getUint32(i,true), f=(i)=>dv.getFloat32(i,true);let at=0;
 const matrix=new T.Matrix4(),obj=new T.Object3D(),col=new T.Color();
 for(let cell=0;cell<(kit?1:cfg.count);cell++){
  if(u(at)!==0x314c424f)throw Error('Повреждён файл геометрии');
  let x=u(at+4),y=u(at+8),n=u(at+12),k=u(at+16),s=u(at+20);at+=24;
  let id=Math.floor(x/3)*6+Math.floor(y/3);
  if(!groups.has(id)) groups.set(id,{mx:-1312+(Math.floor(x/3)+.5)*504,mz:-1412+(Math.floor(y/3)+.5)*504,sections:Array.from({length:15},()=>[]),inst:[[],[],[]]});
  const g=groups.get(id);
  for(let a=0;a<n;a++){
   let slot=u(at),v=u(at+4),l=u(at+8);at+=12;
   g.sections[slot].push([at,v,l]);at+=24*v+4*l;
  }
  for(let a=0;a<k;a++,at+=36)g.inst[u(at+32)].push(at);
  for(let a=0;a<s;a++)at+=12+u(at+8)*12
 }
 if(!kit)grid=new Uint16Array(data,at,4032*4032);
 const assembly=new T.Group();scene.add(assembly);
 for(const group of groups.values()){
  const tile=new T.Group();assembly.add(tile);tile.userData=group;
  group.sections.forEach((chunks,i)=>{
   if(!chunks.length)return;
   const N=chunks.reduce((a,c)=>a+c[1],0),L=chunks.reduce((a,c)=>a+c[2],0);
   const pos=new Float32Array(N*3),uv=new Float32Array(N*2),cl=new Float32Array(N*3),ix=new Uint32Array(L);
   let b=0,bi=0;
   for(let [off,v,l] of chunks){
    const base=b;
    for(let j=0;j<v;j++,off+=24,b++){
     pos[3*b]=f(off);pos[3*b+1]=f(off+8);pos[3*b+2]=f(off+4);uv[2*b]=f(off+12);uv[2*b+1]=f(off+16);
     for(let h=0;h<3;h++)cl[3*b+h]=palette[dv.getUint8(off+20+h)]
    }
    for(let j=0;j<l;j+=3,off+=12){ix[bi++]=base+u(off);ix[bi++]=base+u(off+8);ix[bi++]=base+u(off+4)}
   }
   const geo=new T.BufferGeometry();geo.setAttribute('position',new T.BufferAttribute(pos,3));geo.setAttribute('uv',new T.BufferAttribute(uv,2));
   geo.setAttribute('color',new T.BufferAttribute(cl,3));geo.setIndex(new T.BufferAttribute(ix,1));geo.computeVertexNormals();
   const m=new T.Mesh(geo,materials[i]);m.castShadow=i>=8||[2,3,7].includes(i);m.receiveShadow=true;m.userData.slot=i;tile.add(m)
  });
  group.inst.forEach((arr,k)=>{
   if(!arr.length)return;
   const m=new T.InstancedMesh(shapes[k],new T.MeshLambertMaterial({flatShading:true}),arr.length);
   let i=0;
   for(const a of arr){
     obj.position.set(f(a),f(a+8),f(a+4));obj.rotation.y=-rad(f(a+24));obj.scale.set(f(a+12),f(a+20),f(a+16));obj.updateMatrix();matrix.copy(obj.matrix);m.setMatrixAt(i,matrix);m.setColorAt(i++,col.setHex(u(a+28)))
   }
   m.castShadow=k!==1;m.receiveShadow=true;
   if(k===2){
     const crowns=new T.InstancedMesh(shapes[k],new T.MeshLambertMaterial({flatShading:true}),arr.length*3);
     let h=0;
     for(const a of arr)for(let side=0;side<3;side++){
       let b=side*2.094395+f(a+24);
       obj.position.set(f(a)+Math.cos(b)*f(a+12)*.23,f(a+8)+f(a+20)*(.19*Math.sin(b*2.6)),f(a+4)+Math.sin(b)*f(a+16)*.224);
       obj.rotation.y=b;obj.scale.set(f(a+12)*.77,f(a+20)*.7,f(a+16)*.77);obj.updateMatrix();
       crowns.setMatrixAt(h,obj.matrix);crowns.setColorAt(h++,col.setHex(u(a+28)).multiplyScalar(1+Math.sin(b)*.26))
     }
     crowns.castShadow=true;crowns.receiveShadow=true;crowns.userData.prop=4;tile.add(crowns)
   }
   if(k===0)for(const a of arr)if(u(a+28)===0xffdb8e)lamps.push([f(a),f(a+8),f(a+4)]);
   m.userData.prop=k+1;tile.add(m)
  });
  group.sections=null;group.inst=null
 }
 return assembly
}
async function main(){
 const raw=Uint8Array.from(atob(el('geo').textContent),c=>c.charCodeAt(0));el('geo').remove();
 const data=await new Response(new Blob([raw]).stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
 scene=new T.Scene();cam=new T.PerspectiveCamera(53,1,.12,15800);
 renderer=new T.WebGLRenderer({canvas:c,antialias:true,logarithmicDepthBuffer:true,powerPreference:'high-performance'});
 renderer.shadowMap.enabled=true;renderer.shadowMap.type=T.PCFShadowMap;renderer.shadowMap.autoUpdate=false;
 renderer.toneMapping=T.ACESFilmicToneMapping;renderer.toneMappingExposure=1;
 const loader=new T.TextureLoader();
 const mats=await Promise.all(['','River','Panels','Glass','Asphalt','Signs','','',...cfg.catalog.map(a=>a.code)].map(async(n,i)=>{
   let o={side:T.DoubleSide,vertexColors:true,roughness:.88,metalness:.02};
   if(n){
    o.map=await loader.loadAsync(cfg.tex[n]);o.map.colorSpace=T.SRGBColorSpace;o.map.flipY=false;o.map.wrapS=o.map.wrapT=T.RepeatWrapping;o.map.anisotropy=4;
    if(i!==5){o.roughnessMap=await loader.loadAsync(cfg.tex[n+'_R']);o.roughnessMap.flipY=false;o.roughnessMap.wrapS=o.roughnessMap.wrapT=T.RepeatWrapping}
    if(i===5){o.emissiveMap=o.map;o.emissive=new T.Color(0xffffff);o.emissiveIntensity=.27}
    if(i===1){o.metalness=.08;o.roughness=.9}
   }
   const material=new T.MeshStandardMaterial(o);
   if(i===2||i===3||i>=8)material.onBeforeCompile=shader=>{
     shader.uniforms.uNight=nightLevel;
     shader.fragmentShader='uniform float uNight;\n'+shader.fragmentShader.replace('#include <emissivemap_fragment>',`#include <emissivemap_fragment>
       vec2 pane=floor(vMapUv*4.);
       float on=step(.57,fract(sin(dot(pane,vec2(37.45,11.79)))*8247.6));
       float glass=1.-smoothstep(.18,.39,texture2D(map,vMapUv).r);
       totalEmissiveRadiance+=vec3(1.,.58,.23)*glass*on*uNight;`)
   };
   return material
 }));
 [water,asphalt,glow]=[mats[1],mats[4],mats[5]];
 root=batchScene(data,mats);buildKits(mats);makeInk();
 sun=new T.DirectionalLight(0xffe4bf,2.2);sun.castShadow=true;sun.shadow.mapSize.set(2048,2048);
 sun.shadow.normalBias=.07;sun.shadow.bias=-.00006;scene.add(sun,sun.target);
 light=new T.HemisphereLight(0xd6e9ff,0xb6977e,1.7);scene.add(light);
 skybox=new T.Mesh(new T.SphereGeometry(11000,32,18),new T.ShaderMaterial({
  side:T.BackSide,depthWrite:false,uniforms:{upper:{value:new T.Color()},lower:{value:new T.Color()},solar:{value:new V()}},
  vertexShader:'varying vec3 d;void main(){d=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
  fragmentShader:'varying vec3 d;uniform vec3 upper;uniform vec3 lower;uniform vec3 solar;void main(){vec3 v=normalize(d);float h=pow(max(0.,v.y),.53);float a=max(0.,dot(v,solar));gl_FragColor=vec4(mix(lower,upper,h)+vec3(1.,.8,.54)*(pow(a,160.)*.45+pow(a,1800.)*.85),1.);\n#include <colorspace_fragment>\n}'
 }));skybox.renderOrder=-10;scene.add(skybox);
 scene.fog=new T.FogExp2(0xffdab0,.0001);
 function line(pts,color,y,alpha=1){
   let o=new T.Line(new T.BufferGeometry().setFromPoints(pts.map(([x,z])=>new V(x,y,z))),new T.LineBasicMaterial({color,transparent:true,opacity:alpha,depthTest:false,depthWrite:false,fog:false}));
   o.renderOrder=5;scene.add(o);return o
 }
 outline=line([...border,border[0]],0xff604e,12);
 roadline=line(points,0xffd15e,18);
 buildPlayer();
 const bulb=new T.BufferGeometry();bulb.setAttribute('position',new T.Float32BufferAttribute(lamps.flat(),3));
 scene.userData.lights=new T.Points(bulb,new T.PointsMaterial({color:0xffdb87,size:1.28,transparent:true,opacity:.84,depthWrite:false,blending:T.AdditiveBlending}));scene.add(scene.userData.lights);
 let d=new Float32Array(5400);for(let i=0;i<d.length;i++)d[i]=Math.random()*52-26;
 const rg=new T.BufferGeometry();rg.setAttribute('position',new T.BufferAttribute(d,3));drops=new T.Points(rg,new T.PointsMaterial({color:0xdddfff,size:.08,transparent:true,opacity:.53}));scene.add(drops);
 setWeather();resize();controls();drawBase();sync();if(location.hash==='#kit')mode('kit');el('load').style.display='none';requestAnimationFrame(frame);
 window.demoState=()=>({x:p.x,y:p.z,speed:p.speed,mode:p.mode,auto:p.tour,progress:p.d,next:p.next,triangles:tris,ink,kit:kitIndex+1,building:visiting?.code,valid:valid(p.x,p.z)})
}
function buildPlayer(){
 player=new T.Group();car=new T.Group();walk=new T.Group();player.add(car,walk);scene.add(player);
 function part(g,shape,color,x,y,z,sx,sy,sz,met=0){
 let m=new T.Mesh(shape,new T.MeshStandardMaterial({color,metalness:met,roughness:met?.29:.66}));m.castShadow=true;
 m.position.set(x,y,z);m.scale.set(sx,sy,sz);g.add(m);return m}
 const B=new T.BoxGeometry(),C=new T.CylinderGeometry(.5,.5,1,20),S=new T.SphereGeometry(.5,16,10);
 const body=new RoundedBoxGeometry(1,1,1,3,.093);
 part(car,body,0x202732,0,.42,0,4.48,.3,1.86);
 part(car,body,0xe34b26,0,.76,0,4.45,.67,1.86,.24);
 const cabin=new T.BoxGeometry(1,1,1);
 const vv=cabin.attributes.position;
 for(let i=0;i<vv.count;i++)if(vv.getY(i)>0){vv.setX(i,vv.getX(i)*.646-.033);vv.setZ(i,vv.getZ(i)*.87)}
 cabin.computeVertexNormals();
 part(car,cabin,0x284455,-.22,1.29,0,3,.54,1.78,.25);
 part(car,body,0xe35534,-2.12,1.105,0,.16,.074,1.67,.18);
 part(car,body,0x2d3033,-2.238,.702,0,.038,.298,1.64);
 part(car,body,0xaab7c0,-2.25,.535,0,.038,.031,1.74);
 part(car,body,0x24282b,-2.248,.353,0,.035,.116,1.52);
 for(let side of [-1,1]) {
  part(car,body,0x20252a,.55,1.149,side*1.047,.27,.16,.244);
  part(car,body,0xd25130,.58,1.197,side*1.044,.254,.094,.245);
  part(car,B,0x10171a,-.155,1.31,side*.83,.115,.48,.047);
  part(car,C,0x8b959e,-2.25,.313,.586*side,.136,.134,.136,.3).rotation.z=Math.PI/2;
  part(car,body,0xd24a29,-1.47,1.30,side*.805,.112,.712,.09).rotation.z=-.66
 }
 for(let r=0;r<6;r++)part(car,B,0x56656b,-1.689+r*.054,1.113+r*.067,0,.02,.008,1.51);
 part(car,body,0xe93d22,-1.315,1.53,0,.075,.071,.74).material.emissive.set(0xfe3510);
 part(car,body,0xed552a,-.321,1.562,0,2.02,.106,1.62,.24);
 for(let s of [-1,1]){
   for(let end of [-1,1]){
    part(car,C,0x1e2430,end*1.43,.365,.92*s,.74,.24,.74).rotation.x=Math.PI/2;
    part(car,C,0xb5c4cd,end*1.43,.365,1.052*s,.38,.035,.38,.45).rotation.x=Math.PI/2
   }
   part(car,body,0xb3110e,-2.268,.718,s*.572,.044,.174,.445).material.emissive.set(0xbc1008);
   part(car,B,0xffc16b,-2.292,.733,s*.568,.022,.045,.395).material.emissive.set(0xfe6630);
   part(car,B,0xffe4bd,2.24,.81,s*.6,.05,.17,.51).material.emissive.set(0xffe2ab);
   part(car,B,0xff5a29,-.51,1.21,s*.828,.084,.61,.055);
   part(car,B,0x30384a,.74,1.17,s*.99,.25,.14,.32)
 }
 // One soft light for the paired headlamps and a small fill over the rear glass.
 beam=new T.SpotLight(0xffe0a2,0,46,.48,.61,1.8);
 beam.position.set(2.18,.92,0);beam.target.position.set(15.5,-.63,0);
 carRim=new T.PointLight(0xffb56d,0,7.8,1.8);
 carRim.position.set(-2.3,3.54,.85);car.add(beam,beam.target,carRim);
 let plate=document.createElement('canvas');plate.width=384;plate.height=100;
 const pc=plate.getContext('2d');pc.fillStyle='#f0f2e5';pc.fillRect(0,0,384,100);pc.fillStyle='#325695';pc.fillRect(0,0,33,100);pc.fillStyle='#ffd03a';pc.fillRect(5,35,23,12);
 pc.fillStyle='#131f27';pc.font='bold 62px Arial';pc.textAlign='center';pc.fillText('ОБОЛОНЬ',206,73);
 const plateMat=new T.MeshBasicMaterial({map:new T.CanvasTexture(plate)});
 const sign=new T.Mesh(new T.PlaneGeometry(.607,.148),plateMat);sign.rotation.y=-Math.PI/2;sign.position.set(-2.264,.68,0);car.add(sign);
 const shade=new T.Mesh(new T.CircleGeometry(1,32),new T.MeshBasicMaterial({color:0x15202b,opacity:.44,transparent:true,depthWrite:false}));shade.rotation.x=-Math.PI/2;shade.position.y=.015;shade.scale.set(2.61,1.22,1);car.add(shade);
 part(walk,C,0xd45b33,0,1.155,0,.43,.63,.53);part(walk,S,0xc88b62,0,1.63,0,.32,.37,.3);part(walk,S,0x263849,-.026,1.734,0,.326,.18,.35);
 for(let k of [-1,1]){
    for(let b of [false,true]){
      let h=new T.Group();h.position.set(0,b?1.38:.89,k*(b?.304:.118));h.userData.swing=k*(b?-1:1);walk.add(h);
      part(h,C,b?0xb66644:0x24354b,0,b?-.31:-.41,0,b?.145:.19,b?.62:.82,b?.15:.185);
      if(!b)part(h,B,0x22262d,.074,-.806,0,.33,.136,.19)
    }
 }
 goal=new T.Group();scene.add(goal);
 const ring=new T.Mesh(new T.TorusGeometry(4.5,.13,6,40),new T.MeshBasicMaterial({color:0xffc644}));ring.rotation.x=Math.PI/2;goal.add(ring);
 goal.add(new T.Mesh(new T.CylinderGeometry(4.4,4.4,12,32,1,true),new T.MeshBasicMaterial({color:0xffcd54,transparent:true,opacity:.2,side:T.DoubleSide,depthWrite:false})));goal.children[1].position.y=6
}
let shadowX=1e6,shadowZ=0,shadowSize=0;
function setWeather(){
 beam.intensity=time===2?790:time===1?166:0;carRim.intensity=time===2?7.2:time===1?1.5:0;
 nightLevel.value=time===2?1.12:time===1?.15:0;scene.userData.lights.visible=time!==0&&p.mode!=="kit";
 const [hi,lo,col,st,amb,vec]=rain&&time===2?[0x0d1a36,0x3c4967,0x85b5dc,.77,.89,[-1,.73,-1]]:rain?[0x617384,0xbfc4c9,0xb6c3df,1.1,1.55,[1,1,0]]:[[0x328cbd,0xffedc6,0xffe2b6,2.84,1.62,[-1,.96,.53]],[0x706ab4,0xffb46a,0xffae60,3.5,1.2,[-1,.32,-.35]],[0x081333,0x405177,0x83aeff,.75,.78,[.4,.45,-1]]][time];
 let u=skybox.material.uniforms;u.upper.value.set(hi);u.lower.value.set(lo);u.solar.value.set(...vec).normalize();
 scene.fog.color.set(lo);sun.color.set(col);sun.intensity=st;light.intensity=amb;light.color.set(time===2?0x8cafe1:0xe6f0ff);glow.emissiveIntensity=time===2?1.16:.28;
 asphalt.roughness=rain?.21:.91;asphalt.color.set(rain?0xb8c3cc:0xffffff);water.color.set(time===1?0xf8c9b3:0xebffff);
 shadowX=1e6;el('weather').textContent=rain?'Дождь':'Ясно';el('weather').classList.toggle('on',rain);
 el('light').textContent=['☀　День','◐　Закат','☾　Ночь'][time]
}
function updateSun(x,z,r){
 if(Math.hypot(x-shadowX,z-shadowZ)>r*.32||r!==shadowSize){
   shadowX=x;shadowZ=z;shadowSize=r;
   sun.target.position.set(x,0,z);sun.position.copy(sun.target.position).addScaledVector(skybox.material.uniforms.solar.value,r*2.3);
   Object.assign(sun.shadow.camera,{left:-r,right:r,top:r,bottom:-r,near:1,far:r*5});sun.shadow.camera.updateProjectionMatrix();renderer.shadowMap.needsUpdate=true
 }
}
function resize(){mobile=innerWidth<790;cam.aspect=innerWidth/innerHeight;cam.updateProjectionMatrix();renderer.setPixelRatio(Math.min(devicePixelRatio,1.5));renderer.setSize(innerWidth,innerHeight,false);fitInk()}
const base=document.createElement('canvas');base.width=490;base.height=492;
function drawBase(){
 const g=base.getContext('2d');g.fillStyle='#203841';g.fillRect(0,0,490,492);g.scale(.176,.176);g.translate(1145,1265);
 function path(arr){g.beginPath();for(let [x,y] of arr)g.lineTo(x,y)}
 path(border);g.fillStyle='#3c5754';g.fill();g.save();g.clip();
 for(const list of cfg.wet){
  g.beginPath();for(let ring of list){for(let [i,[x,z]] of ring.entries())if(i)g.lineTo(x,z);else g.moveTo(x,z);g.closePath()}
  g.fillStyle='#1e526a';g.fill('evenodd')
 }
 g.strokeStyle='#9caa9b';g.lineWidth=8;for(let a of cfg.roads){path(a);g.stroke()}
 g.restore();path([...border,border[0]]);g.strokeStyle='#ff7766';g.lineWidth=11;g.stroke();
 path(points);g.strokeStyle='#ffcc5f';g.lineWidth=14;g.stroke();
 for(let [_,x,z] of stops){g.beginPath();g.arc(x,z,19,0,TAU);g.fillStyle='#ffe3a4';g.fill()}
}
function miniMap(){
 ctx.drawImage(base,0,0);ctx.save();
 let sky=p.mode==='sky';ctx.translate(((sky?target.x:p.x)+1145)*.176,((sky?target.z:p.z)+1265)*.176);ctx.rotate(sky?-Math.PI/2:p.a);
 ctx.lineWidth=5;ctx.strokeStyle='#152733';ctx.fillStyle='#ffffff';ctx.beginPath();ctx.moveTo(19,0);ctx.lineTo(-13,12);ctx.lineTo(-8,0);ctx.lineTo(-13,-12);ctx.closePath();ctx.stroke();ctx.fill();ctx.restore();
 ctx.font='700 22px Arial';ctx.fillStyle='#d9edea';ctx.fillText('N ↑',420,41)
}
const tags=[];
function sync(){
 for(let key of ['sky','foot','drive','kit'])el(key).classList.toggle('on',key===p.mode);
 el('tour').classList.toggle('on',p.tour);el('tour').innerHTML=p.tour?'Ⅱ Остановить <b>Авто</b>':'▶ Автозаезд <b>3,41 км</b>';
 outline.visible=p.mode==='sky';roadline.visible=outline.visible&&markers;player.visible=p.mode!=='sky'&&p.mode!=='kit';
 kitVisibility()
 walk.visible=p.mode==='foot';car.visible=p.mode==='drive';shadowX=1e6;
 el('marks').classList.toggle('on',markers);
 el('tags').hidden=!outline.visible||!markers;
 cam.fov=p.mode==='sky'?49:p.mode==='kit'?38:64;cam.near=outline.visible?.6:.12;cam.updateProjectionMatrix()
}
function mode(m){
 if(visiting){target.y=5;visiting=null}
 if(m==='sky'&&p.mode!=='sky'&&p.mode!=='kit'){target.set(p.x,0,p.z);zoom=390;elev=.84;az=0}
 p.mode=m;p.tour=false;p.speed=0;p.look=0;sync()
}
function jump(i){
 if(i<0)return;
 const [name,x,z,a]=places[i];Object.assign(p,{x,z,a:rad(a)});mode(i===5||i===6?'foot':'drive');el('where').value=-1
}
function reset(){visiting=null;target.y=5;p={...fresh,mode:'drive'};sync()}
function controls(){
 el('visit').onclick=()=>{
  const item=cfg.panelTour.views[kitIndex], [x,z]=item.eye, [tx,tz]=item.target;
  Object.assign(p,{x,z,a:Math.atan2(tz-z,tx-x)});mode('sky');visiting=item;
  target.set(tx,height(x,z)+item.height*.4,tz);
  elev=.405;az=Math.atan2(x-tx,z-tz);
  zoom=Math.max(68,1.87*item.height,55/cam.aspect)
 };
 el('ink').onclick=()=>{ink=!ink;el('ink').classList.toggle('on',ink)};
 cfg.catalog.forEach((s,i)=>{
  const b=document.createElement('button');b.textContent=i+1;b.title=s.name;b.onclick=()=>selectKit(i);el('numbers').append(b)
 });
 selectKit(0);
 addEventListener('resize',resize);
 places.forEach(([label,x,z],i)=>{
  el('where').add(new Option((i+1)+'　'+label,i));
  const b=document.createElement('button');b.textContent=label;b.onclick=()=>jump(i);el('tags').append(b);tags.push([b,x,z,i])
 });
 el('where').onchange=e=>{jump(+e.target.value);e.target.blur()};
 for(let k of ['sky','foot','drive','kit'])el(k).onclick=()=>mode(k);
 el('tour').onclick=()=>{if(p.tour){mode('drive');return}reset();p.tour=true;sync()};
 el('full').onclick=()=>{mode('sky');az=0;elev=1.568;target.set(220,0,127.5);zoom=Math.max(3070,3075/cam.aspect)};
 el('marks').onclick=()=>{markers=!markers;sync()};
 el('hint').onclick=()=>{el('help').hidden=!el('help').hidden};
 el('light').onclick=()=>{time=(time+1)%3;setWeather()};el('weather').onclick=()=>{rain=!rain;setWeather()};
 el('reset').onclick=reset;
 addEventListener('keydown',e=>{
 if(e.target.tagName==='SELECT')return;
 const k=e.code;if(['Space','ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(k))e.preventDefault();
 keys.add(k);if(e.repeat)return;
 if(k==='KeyB')el('ink').click();
 if(k==='KeyH')mode(p.mode==='kit'?'sky':'kit');
 if(p.mode==='kit'){
 if(/^Digit[1-7]$/.test(k)){selectKit(+k.at(-1)-1);return}
 if(k==='ArrowRight'||k==='ArrowLeft')selectKit((kitIndex+(k==='ArrowRight'?1:6))%7);
 if(k==='Escape')mode('sky');
 }
 if(['KeyW','KeyA','KeyS','KeyD','Space','ArrowUp','ArrowLeft','ArrowDown','ArrowRight'].includes(k)&&p.tour)mode('drive');
 if(k==='KeyE')mode(p.mode==='drive'?'foot':'drive');if(k==='KeyR')reset();if(k==='KeyM')mode('sky');
 if(k==='KeyG')el('weather').click();if(k==='KeyT')el('light').click();if(k==='Escape')el('help').hidden=true;
 if(/^Digit[1-9]$/.test(k))jump(+k.at(-1)-1)
 });
 addEventListener('keyup',e=>keys.delete(e.code));addEventListener('blur',()=>{keys.clear();drag=null});
 c.oncontextmenu=e=>e.preventDefault();
 c.onpointerdown=e=>{c.setPointerCapture(e.pointerId);drag=[e.clientX,e.clientY,e.button]};
 c.onpointerup=c.onpointercancel=()=>drag=null;
 c.onpointermove=e=>{
 if(!drag)return;let dx=e.clientX-drag[0],dy=e.clientY-drag[1];drag[0]=e.clientX;drag[1]=e.clientY;
 if(p.mode==='kit'){kitAz-=dx*.006;kitEl=clamp(kitEl+dy*.004,-.06,1.48);return}
 if(p.mode!=='sky'){p.look=clamp(p.look-dx*.006,-2.5,2.5);return}
 if(drag[2]===2||e.shiftKey){
   let f=zoom/innerHeight;target.x-=f*(dx*Math.cos(az)+dy*Math.sin(az));target.z-=f*(dy*Math.cos(az)-dx*Math.sin(az))
 }else{az-=dx*.005;elev=clamp(elev+dy*.004,.15,1.568)}
 };
 c.onwheel=e=>{if(p.mode==='kit')kitZoom=clamp(kitZoom*Math.exp(e.deltaY*.001),.45,2);else if(p.mode==='sky')zoom=clamp(zoom*Math.exp(e.deltaY*.001),64,5500);else scale=clamp(scale*Math.exp(e.deltaY*.001),.5,2.1)};
 mini.onclick=e=>{
 let rect=mini.getBoundingClientRect(),x=(e.clientX-rect.left)*490/rect.width/.176-1145,z=(e.clientY-rect.top)*492/rect.height/.176-1265;
 if(p.mode==='sky'){visiting=null;target.set(x,0,z);zoom=Math.min(zoom,375);return}
 if(valid(x,z)){p.x=x;p.z=z;mode('foot')}
 };
}
function update(dt){
 if(p.mode==='kit'){kitView();return}
 let held=(...v)=>+v.some(a=>keys.has(a)),gas=held('KeyW','ArrowUp')-held('KeyS','ArrowDown'),steer=held('KeyD','ArrowRight')-held('KeyA','ArrowLeft');
 let sky=p.mode==='sky',drive=p.mode==='drive',u=0,w=0;stuck=false;
 if(sky){
   if(visiting&&(steer||gas||drag?.[2]===2)){visiting=null;target.y=5}
   target.x+=dt*zoom*.6*(steer*Math.cos(az)-gas*Math.sin(az));target.z-=dt*zoom*.6*(gas*Math.cos(az)+steer*Math.sin(az));
   target.x=clamp(target.x,-920,1385);target.z=clamp(target.z,-1085,1365);
   cam.position.set(target.x+zoom*Math.sin(az)*Math.cos(elev),zoom*Math.sin(elev)+(visiting?target.y:8),target.z+zoom*Math.cos(az)*Math.cos(elev));cam.lookAt(target);
   updateSun(target.x,target.z,Math.ceil(zoom/180)*180);
 }else{
   if(p.tour){
    let [x0,z0]=sample(p.d-6),[x1,z1]=sample(p.d+6);
    let straight=Math.min(1,Math.hypot(x1-x0,z1-z0)/12);
    p.speed=straight>.99?29:9;
    p.d=Math.min(p.d+dt*p.speed,cum.at(-1));[p.x,p.z]=sample(p.d);
    [x0,z0]=sample(p.d-2);[x1,z1]=sample(p.d+3);
    p.a=Math.atan2(z1-z0,x1-x0);if(p.d===cum.at(-1))mode('drive')
   }else{
    if(drive){
     let t=held('Space')?0:gas*(gas<0?10:(mask(p.x,p.z)&4096?29:9)),a=dt*(held('Space')?27:gas?9.5:4.5);
     p.speed+=clamp(t-p.speed,-a,a);
     p.a+=steer*dt*clamp(p.speed*.235,-1.32,1.32)/(1+Math.abs(p.speed)*.024)
    }else{p.speed=gas*(held('ShiftLeft','ShiftRight')?6.5:3.5);p.a+=steer*dt*2}
    u=Math.cos(p.a);w=Math.sin(p.a);
    let steps=Math.max(1,Math.ceil(Math.abs(p.speed)*dt/.55));
    for(let i=0;i<steps;i++){
     let x=p.x+u*p.speed*dt/steps,z=p.z+w*p.speed*dt/steps,ok=valid(x,z);
     if(drive)for(let d of [-2.25,2.25])for(let s of [-1.06,1.06])ok=ok&&valid(x+d*u-w*s,z+d*w+u*s);
     if(!ok){p.speed=0;stuck=true;break}p.x=x;p.z=z
    }
   }
   if(!drag)p.look*=Math.exp(-4*dt);
   let ground=height(p.x,p.z)+.04;
   player.position.set(p.x,ground,p.z);player.rotation.y=-p.a;
   for(let limb of walk.children)if(limb.userData.swing)limb.rotation.z=limb.userData.swing*Math.sin(performance.now()*.012)*.47*clamp(Math.abs(p.speed)*.3,0,1);
   let length=(drive?8.3:4.15)*scale;let a=p.a+p.look;
   for(let r=.6;r<length;r+=.32)if(mask(p.x-r*Math.cos(a),p.z-r*Math.sin(a))&8192){length=Math.max(.5,r-.49);break}
   cam.position.set(p.x-length*Math.cos(a),ground+(drive?1.95:1.62)+length*.28,p.z-length*Math.sin(a));
   cam.lookAt(p.x+3*Math.cos(a),ground+(drive?1.3:1.35),p.z+3*Math.sin(a));updateSun(p.x,p.z,180)
 }
 if(!sky&&p.next<stops.length&&Math.hypot(p.x-stops[p.next][1],p.z-stops[p.next][2])<10)p.next++;
 goal.visible=!sky&&markers&&p.next<stops.length;if(goal.visible){let [_,x,z]=stops[p.next];goal.position.set(x,height(x,z)+.2,z)}
 scene.fog.density=sky?(rain?.00012:.000049)*Math.min(1,1550/zoom):rain?.0023:time===2?.00182:.00096;
 for(const t of root.children){
   let d=Math.hypot(t.userData.mx-cam.position.x,t.userData.mz-cam.position.z);
   t.visible=sky?zoom>550||d<Math.max(800,zoom*2.75):d<1255;
   if(t.visible)for(let m of t.children)if(m.userData.prop)m.visible=m.userData.prop===4?(!sky&&d<465):m.userData.prop===3?(sky||d<755):(sky?zoom<1600:d<650)
 }
 skybox.position.copy(cam.position);drops.visible=rain&&!sky;
 if(drops.visible){drops.position.copy(cam.position);const a=drops.geometry.attributes.position;for(let i=0;i<a.count;i++){let y=a.getY(i)-dt*18;a.setY(i,y< -26?26:y)}a.needsUpdate=true}
 water.map.offset.x+=dt*.003;
}
function hud(){
 if(p.mode==='kit')return;
 let sky=p.mode==='sky';const used=[];
 if(sky&&markers)for(let [b,x,z,i] of tags){
  let v=new V(x,30,z).project(cam),u=innerWidth*(v.x+1)*.5,w=innerHeight*(1-v.y)*.5-14;
  let ok=!visiting&&v.z<1&&v.z>0&&u>55&&u<innerWidth-55&&w>60&&w<innerHeight-54&&!(w<310&&u<323)&&!(w<110&&u>innerWidth-390)&&!(u>innerWidth-298&&w>innerHeight-335)&&!(w>innerHeight-110&&u<380)&&!used.some(([a,b])=>Math.abs(a-u)<111&&Math.abs(b-w)<43);
  b.hidden=!ok;if(ok){b.style.left=u+'px';b.style.top=w+'px';used.push([u,w])}
 }
 if(visiting){
  el('label').textContent=visiting.code+' · '+cfg.catalog[kitIndex].name;
  el('v').textContent=visiting.levels+' эт.';
  el('info').textContent='Выберите «Пешком», чтобы спуститься к фасаду. Клавиша H вернёт вас к моделям.';
  miniMap();return
 }
 el('label').textContent=sky?'Граница карты':p.tour?'Автозаезд':p.mode==='drive'?'Автомобиль':'Пешком';
 el('v').textContent=sky?Math.round(cam.position.y)+' м ↑':Math.round(Math.abs(p.speed)*3.6)+' км/ч';
 el('info').textContent=sky?'Мышь поворачивает вид. Колесо меняет высоту. Правой кнопкой можно сдвинуть карту.':stuck?'Препятствие. Сдайте назад или нажмите R.':p.next===stops.length?'Заезд завершён. Все точки пройдены.':p.tour?'Следующая точка — '+stops[p.next][0]+' · '+(p.d/1000).toFixed(2)+' км':'Цель — '+stops[p.next][0]+' · '+Math.round(Math.hypot(p.x-stops[p.next][1],p.z-stops[p.next][2]))+' м. WASD — движение, E — смена режима.';
 miniMap()
}
function frame(ms){
 const dt=Math.min(.08,(ms-last)*.001||.016);last=ms;
 update(dt);paint();hud();requestAnimationFrame(frame)
}
main().catch(e=>{console.error(e);el('status').textContent='Не удалось открыть сцену. Нужен актуальный Chrome или Edge с WebGL 2. '+e.message})

// Render the models from the actual OBL1 geometry to a printable typology plate.
// Call from the gallery, e.g. window.renderCatalog() for an offline PNG data URL.
window.renderCatalog=()=>{
 if(p.mode!=='kit')throw Error('Open Дома / H before exporting.');
 let prev=[kitIndex,kitAz,kitEl,kitZoom,time,rain,ink];
 time=0;rain=false;ink=true;setWeather();
 const w=568,h=590,m=32,gap=14,bh=696;
 const out=document.createElement('canvas');out.width=m*2+w*4+gap*3;out.height=156+2*bh+gap+76;
 let W=out.width,H=out.height;
 const d=out.getContext('2d'),dark='#171b2b',paper='#fff1cd',yellow='#ffbf40',red='#f45c36';
 function rect(x,y,l,k,color){d.fillStyle=color;d.fillRect(x,y,l,k)}
 function txt(s,x,y,sz,color,font='bold',align='left',limit=530){
  d.fillStyle=color;d.textAlign=align;d.font=font+' '+sz+'px Arial, sans-serif';d.fillText(s,x,y,limit)
 }
 function polygon(points,color,opacity=1){
  d.globalAlpha=opacity;d.beginPath();for(let [x,y] of points)d.lineTo(x,y);d.closePath();d.fillStyle=color;d.fill();d.globalAlpha=1
 }
 rect(0,0,W,H,dark);
 polygon([[0,0],[660,0],[590,133],[0,133]],yellow);
 for(let i=0;i<4;i++)polygon([[680+26*i,0],[690+26*i,0],[620+26*i,133],[610+26*i,133]],red);
 txt('ОБОЛОНЬ',m,105,105,dark,'italic 1000');
 txt('ПАНЕЛЬНЫЕ ДОМА',820,79,57,paper,'bold','left',910);
 txt('КИЕВ    /    ИГРОВАЯ КАРТА    /    ПЛАН  1∶2',824,119,24,yellow,'bold','left',870);
 txt('07 ТИПОВ',W-m,79,56,yellow,'italic 1000','right');
 txt(cfg.panelTour.dots.length+' ДОМОВ НА КАРТЕ',W-m,117,24,paper,'bold','right');
 renderer.setPixelRatio(1);renderer.setSize(w*2,h*2,false);fitInk();
 cam.fov=16;cam.aspect=w/h;cam.updateProjectionMatrix();kitAz=-.54;kitEl=.245;
 let chips=['#ffd577','#48c5c3','#ed6d43','#86a9e4','#aacc65','#ed8da7','#ffd08a'];
 for(let i=0;i<7;i++){
  let x=m+(i%4)*(w+gap),y=156+Math.floor(i/4)*(bh+gap),a=cfg.catalog[i];
  selectKit(i);kitZoom=1.013;kitView(true);paint();
  d.drawImage(c,x,y,w,h);
  polygon([[x,y],[x+114,y],[x+91,y+52],[x,y+52]],dark);
  txt(a.code,x+16,y+36,30,yellow,'italic bold');
  rect(x,y+h,w,bh-h,paper);
  rect(x,y+h,w,5,dark);
  rect(x,y+h+5,12,bh-h-5,chips[i]);
  txt(a.name.toUpperCase(),x+28,y+h+50,36,dark,'italic 1000','left',w-62);
  txt('Модель в '+a.example_levels+' эт.',x+29,y+h+86,23,dark,'normal');
  txt(a.buildings+' на карте',x+w-23,y+h+86,24,dark,'bold','right');
  for(let [j,color] of a.colors.entries())rect(x+w-123+j*25,y+19,24,22,'#'+color);
 }
 let X=m+3*(w+gap),Y=156+bh+gap;
 rect(X,Y,w,bh,'#233747');
 d.save();d.translate(X+238,Y+287);d.scale(.204,.204);
 function path(points){d.beginPath();for(let [x,y] of points)d.lineTo(x,y)}
 path(border);d.closePath();d.fillStyle='#4d625c';d.fill();d.save();d.clip();
 for(let list of cfg.wet){d.beginPath();for(let ring of list){for(let [i,[x,z]] of ring.entries())if(i)d.lineTo(x,z);else d.moveTo(x,z);d.closePath()}d.fillStyle='#115170';d.fill('evenodd')}
 d.strokeStyle='#8d9689';d.lineWidth=5;for(let pts of cfg.roads){path(pts);d.stroke()}
 d.restore();path([...border,border[0]]);d.strokeStyle='#fe835b';d.lineWidth=12;d.stroke();
 for(let [code,x,z] of cfg.panelTour.dots){
  d.beginPath();d.arc(x,z,16,0,TAU);d.fillStyle=chips[+code.slice(1)-1];d.fill();d.strokeStyle=dark;d.lineWidth=4;d.stroke()
 }
 d.restore();txt('N ↑',X+w-24,Y+48,25,paper,'bold','right');
 rect(X,Y+h,w,5,dark);
 txt('РАЗМЕЩЕНИЕ',X+25,Y+h+49,34,paper,'italic bold');
 for(let i=0;i<7;i++){let x=X+26+74*i;rect(x,Y+h+70,14,14,chips[i]);txt(cfg.catalog[i].code,x+19,Y+h+84,18,paper)}
 txt('INK   /   0.2      •      Варианты фасадов назначены процедурно. Масштаб моделей на листе различается.',m,H-29,22,paper,'normal','left',1480);
 txt('© OpenStreetMap contributors    /    ODbL 1.0',W-m,H-29,21,paper,'normal','right',740);
 const url=out.toDataURL('image/png');
 [kitIndex,kitAz,kitEl,kitZoom,time,rain,ink]=prev;
 setWeather();selectKit(kitIndex);kitZoom=prev[3];sync();resize();kitView();paint();return url
};
