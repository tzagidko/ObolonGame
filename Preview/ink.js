// A separate post pass for the standalone preview. UE uses SourceArt/ObolonInk.hlsl.
export const inkFS = `
 varying vec2 vUV;
 uniform sampler2D imageTex;
 uniform highp sampler2D depthTex;
 uniform vec2 texel;
 uniform float logExtent, strength;
 float depthAt(vec2 q) {return texture2D(depthTex,q).x*logExtent;}
 void main() {
    vec2 dx=vec2(texel.x,0.), dy=vec2(0.,texel.y);
    vec3 src=texture2D(imageTex,vUV).rgb;
    gl_FragColor = vec4(src,1.);
    #include <tonemapping_fragment>
    #include <colorspace_fragment>
    if(strength<.5) return;
    src=clamp(gl_FragColor.rgb,0.,1.);
    float z=depthAt(vUV);
    float d=max(abs(depthAt(vUV+dx)+depthAt(vUV-dx)-2.*z),abs(depthAt(vUV+dy)+depthAt(vUV-dy)-2.*z));
    float l=dot(src,vec3(.262,.64,.098));
    float sky=step(logExtent-.0002,z);
    float dist=exp2(z)-1.;
    float fade=mix(1.,.29,smoothstep(95.,700.,dist));
    float edge=max(smoothstep(.022,.105,d),smoothstep(.105,.36,fwidth(l))*.53);
    edge=clamp(edge*fade*.94,0.,1.);
    float x=clamp((l-.48)*1.09+.48,0.,1.)*6.;
    float shade=mix(l,(floor(x)+smoothstep(.40,.60,fract(x)))/6.,.66*(1.-sky));
    vec3 color=vec3(shade)+(src-l)*1.22;
    float shadow=1.-smoothstep(.14,.55,l);
    color+=shadow*vec3(.008,.018,.057)+smoothstep(.53,.96,l)*vec3(.046,.007,-.034);
    vec2 p=gl_FragCoord.xy;
    float lines=(1.-smoothstep(.045,.24,abs(fract((p.x-.82*p.y)*.148)-.5)))*shadow;
    lines+=(1.-smoothstep(.08,.23,abs(fract((p.y+.63*p.x)*.17)-.5)))*smoothstep(.76,.99,shadow)*.72;
    vec2 dots=fract(vec2(p.x+p.y,p.y-p.x)/6.4)-.5;
    lines+=(1.-smoothstep(.08,.24,length(dots)))*.25*(1.-smoothstep(.48,.86,l));
    color*=1.-min(.74,lines*.27*(1.-sky));
    vec3 ink=vec3(.045,.039,.085);
    gl_FragColor=vec4(mix(clamp(color,0.,1.),min(color*.18+ink*.82,ink),edge),1.);
 }
`;
