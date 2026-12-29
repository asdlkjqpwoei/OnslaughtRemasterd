// The field and its cards use the same world-space materials. Gates, flags,
// actors, selection and lights remain live. Indices match Landscape::ChooseBiome.
struct Span
{
	float2 start;
	float2 axis;
	float length;
	float offset;
};
StructuredBuffer<Span> paths : register(t0);
RWTexture2D<float4> surface : register(u0);
cbuffer Region : register(b0)
{
	uint2 origin;
	uint2 extent;
	uint count;
	uint seed;
	float scale;
	uint biome;
};

// Hash integer cell addresses. Different interpolation corners then agree
// exactly on a shared vertex, even if the driver contracts float operations.
float hash(float2 p)
{
	uint2 k=asuint(int2(p));
	uint n=k.x*1597334677u ^ k.y*3812015801u ^ 0x81ca2ecdu;
	n^=n>>16;
	n*=0x7feb352du;
	n^=n>>15;
	n*=0x846ca68bu;
	return (n^(n>>16))/4294967296.0;
}

float noise(float2 p)
{
	float2 f=frac(p);
	f=f*f*(3-2*f);
	float2 i=floor(p);
	return lerp(lerp(hash(i),hash(i+float2(1,0)),f.x),
		lerp(hash(i+float2(0,1)),hash(i+1),f.x),f.y);
}

float edge(float d,float radius,float aa)
{
	return 1-smoothstep(radius-aa,radius+aa,d);
}

float stripe(float x,float width,float aa)
{
	return edge(abs(x),width,aa);
}

// A low granite face with an angular silhouette, a lit upper edge and a cast shadow.
float rock(float2 p)
{
	return max(max(abs(p.x),abs(p.y)*1.17),max(abs(p.x+0.55*p.y)*0.89,abs(p.y-0.61*p.x)*0.91));
}

float3 outcrop(float3 ground,float2 p,float size,float tone,float aa)
{
	float2 q=p/size;
	q.x+=0.17*q.y;
	float shadow=edge(rock(q-float2(0.16,0.33)),1.08,aa/size+0.18);
	float d=rock(q);
	float3 stone=lerp(float3(41,53,50),float3(92,105,93),tone);
	float light=saturate(0.92-dot(q,float2(0.34,0.44)));
	float plane=rock((q+float2(0.18,0.23))*float2(1.18,1.31));
	stone*=0.60+0.34*light+edge(plane,0.94,aa/size)*0.32;
	stone+=edge(d,1,aa/size)*(1-edge(d,0.82,aa/size))*light*14;
	return lerp(ground*(1-0.46*shadow),stone,edge(d,1,aa/size));
}

// Three blades per tuft, pointing in the same general direction as the wind.
float sprig(float2 p,float aa)
{
	float h=saturate(-p.y/4.1);
	float side=min(abs(p.x+h*2.7),abs(p.x-h*3.0));
	float blade=min(abs(p.x-0.53*h),side+0.24*h);
	return stripe(blade,0.69*(1-h)+0.17,aa)*edge(abs(p.y+1.86),2.22,aa);
}

float3 field(float2 p,float dist,float border,float grain,float aa)
{
	float2 q=p+float2(seed%133,seed%197)*8.0;
	float ample=noise(q/98);
	float clumps=noise(q/26+ample*2.1);
	float turf=noise(q/7.1);
	float rough=noise(q*0.48);
	float weight=saturate(0.78*ample+0.44*clumps+0.22*turf-0.18);
	uint palette=(seed^(seed>>4))%5;
	float3 low=float3(21,55,47);
	float3 high=float3(96,139,80);
	float3 dry=float3(125,135,78);

	if(palette==1)
	{
		low=float3(27,54,56);
		high=float3(70,125,112);
		dry=float3(119,141,105);
	}
	else if(palette==2)
	{
		low=float3(49,62,51);
		high=float3(128,134,73);
		dry=float3(173,133,79);
	}
	else if(palette==3)
	{
		low=float3(27,57,60);
		high=float3(81,127,91);
		dry=float3(137,147,89);
	}
	else if(palette==4)
	{
		low=float3(36,56,63);
		high=float3(99,137,129);
		dry=float3(135,150,127);
	}

	float3 grass=lerp(low,high,weight);
	grass+=float3(13,15,7)*smoothstep(0.51,0.56,clumps*0.54+turf*0.46);
	float verge=edge(dist+clumps*15+turf*7,40,7);
	grass=lerp(grass,dry,saturate(verge*0.55+smoothstep(0.64,0.88,turf*0.49+clumps*0.51)*0.56));
	grass+=12*(rough-0.5)+8*(grain-0.5);
	float2 wind=float2(q.x+q.y*0.36,q.y-q.x*0.36);
	float2 cell=floor(wind/16);
	float2 tuft=frac(wind/16)*16-8;
	float r=hash(cell+9);
	tuft-=float2(hash(cell+6),hash(cell+55))*7-3.5;
	tuft.x+=(hash(cell+4)-0.55)*tuft.y;

	if(r>0.50 && scale>1)
	{
		float blades=sprig(tuft,aa);
		grass*=1-0.25*sprig(tuft-float2(0.8,1.2),aa);
		grass+=float3(30,40,16)*blades*(0.36+0.64*r);
		if(r>0.965) grass=lerp(grass,float3(244,207,129),stripe(length(tuft+float2(0,2.5)),0.8,aa)*0.72);
	}

	if(r<0.125)
	{
		grass=outcrop(grass,tuft,1.0+r*11,r*6+0.21,aa);
	}

	float2 tile=floor(wind/68);
	float2 scatter=frac(wind/68)*68-34;
	float2 local=scatter-24*(float2(hash(tile+7),hash(tile+91))-0.5);
	float rotation=hash(tile+568)*6.28318;
	float2 axis=float2(cos(rotation),sin(rotation));
	float2 side=float2(-axis.y,axis.x);
	float chance=hash(tile+353);

	if(chance>0.77 && dist>23)
	{
		float size=4.5+hash(tile+103)*5;
		float3 stones=outcrop(grass,local+axis*3,size,0.71,aa);
		stones=outcrop(stones,local-axis*size,size*0.62,0.89,aa);
		if(chance>0.88) stones=outcrop(stones,local-side*size*1.25,size*0.39,0.56,aa);
		grass=lerp(grass,stones,smoothstep(23,34,dist)*(0.56+0.44*(1-smoothstep(0,67,border))));
	}

	return grass;
}


// Scale the brush, not the lattice. All silhouettes and their cast shadows fit
// inside their jittered cells. A second pass uses the same world-space positions
// for the map picker, with a wider filter for its smaller scale.
struct Patch
{
	float2 p;
	float key;
	float tone;
	float2 anchor;
	float radius;
};

Patch scatterAt(float2 p,float span)
{
	float row=floor(p.y/span);
	float2 skew=float2(hash(row.xx+936)*span,0);
	float2 cell=floor((p+skew)/span);
	Patch plant;
	plant.key=hash(cell+573);
	plant.tone=hash(cell-28);
	float2 jitter=0.37*(float2(hash(cell+89),hash(cell+91))-0.5);
	plant.anchor=(cell+0.5+jitter)*span-skew;
	float size=1.0+0.68*hash(cell+611);
	plant.p=(p-plant.anchor)*size;
	plant.radius=19/size;
	return plant;
}

float oval(float2 p,float2 radii,float aa)
{
	return edge(length(p/radii),1,aa/min(radii.x,radii.y));
}

float3 contact(float3 c,float2 p,float2 radius)
{
	float2 u=p/radius;
	return c*(1-0.43*edge(dot(u,u),0.68,0.67));
}

// Wind scours the steep sides of dunes. Ripples follow the crest and disappear
// on the shaded slip faces. Ribbed cacti grow between the ridges.
float3 dunes(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float2 wind=float2(q.x+q.y*0.4,q.y-q.x*0.4);
	float drift=wind.y+56*broad+13*medium;
	float wave=frac(drift/76);
	float slope=smoothstep(0,0.73,wave)*(1-smoothstep(0.73,1,wave));
	float ridge=stripe(wave-0.73,0.011,0.025);
	float ripples=sin(0.95*drift+1.6*sin(wind.x/17)+medium*5);
	float3 sand=lerp(float3(153,79,43),float3(232,167,84),0.32*broad+0.68*slope);
	sand+=float3(13,16,10)*ridge+(grit*13+5*ripples*slope);
	sand+=float3(9,6,2)*smoothstep(0.42,0.67,medium);
	Patch speck=scatterAt(q,14);
	if(speck.key<0.26) sand=lerp(sand,float3(102,59,38),0.43*oval(speck.p,float2(2.4,1.2),aa));

	if(spot.key>0.71)
	{
		float2 u=spot.p;
		sand=contact(sand,u-float2(3,10),float2(12,5));
		float right=max(abs(u.x-4.1)-4.4,abs(u.y-2)-1.9);
		float left=max(abs(u.x+3.9)-4.1,abs(u.y-5)-1.85);
		float stem=length(float2(u.x,max(abs(u.y)-8,0)))-3.35;
		float arms=min(length(float2(u.x+7.4,max(abs(u.y-1)-4,0))),
			length(float2(u.x-8,max(abs(u.y+2.5)-4.5,0))))-2.1;
		float outline=min(min(right,left),min(stem,arms));
		float ribs=stripe(u.x+1.4,0.52,aa)+stripe(abs(u.x+0.95)-7.6,0.5,aa);
		float3 green=lerp(float3(30,65,48),float3(101,148,69),saturate(0.59-0.035*u.y+0.19*ribs));
		green+=float3(56,49,18)*(0.6*ribs+stripe(outline+0.8,0.36,aa)*0.62);
		sand=lerp(sand,float3(71,58,32),edge(outline,0.86,aa));
		sand=lerp(sand,green,edge(outline,0,aa));
		sand=lerp(sand,float3(236,83,49),oval(u+float2(1.6,11),float2(1.9,1.7),aa));
	}
	else if(spot.key<0.19)
	{
		sand=lerp(sand,outcrop(sand,spot.p,7,0.76,aa)*float3(1.7,1.12,0.69),0.72*edge(rock(spot.p),8,1.3));
	}
	return sand;
}

// Four staggered tiers of snow-capped spruce, with the shaded boughs peeking
// out from underneath each shelf of snow.
float3 spruce(float3 snow,float2 u,float aa)
{
	snow=contact(snow,u-float2(3,10),float2(13,6));
	snow=lerp(snow,float3(77,61,53),edge(max(abs(u.x)-1.6,abs(u.y-9)-4.5),0,aa));
	[unroll]
	for(int j=0;j<4;j++)
	{
		float w=10-1.69*j;
		float2 p=u-float2(0,8-5.6*j);
		float x=abs(p.x);
		float peak=0.76*x-0.66*p.y-0.82*w;
		float bottom=p.y+0.25*x-1.3+0.75*sin(x*2+j);
		float d=max(peak,bottom);
		float3 needle=lerp(float3(19,53,65),float3(44,98,107),saturate(0.42-p.x*0.12));
		float3 powder=lerp(float3(239,250,249),float3(131,180,206),smoothstep(-2,3,p.x));
		needle=lerp(needle,powder,edge(max(peak,bottom+2.6+0.38*p.x),-0.23,aa));
		snow=lerp(snow,needle,edge(d,0,aa));
	}
	return snow;
}

float3 glacier(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float fleck=0.67*medium+0.33*broad;
	float3 snow=lerp(float3(130,166,192),float3(227,241,245),smoothstep(0.05,0.95,fleck));
	snow+=12*smoothstep(0.45,0.49,fleck)+grit*6;
	snow-=float3(28,21,10)*stripe(fleck-0.35,0.022,0.034);
	Patch frost=scatterAt(q,13);
	if(frost.key<0.115) snow+=34*oval(frost.p,float2(1.5,0.86),aa);
	if(spot.key>0.49)
	{
		snow=spruce(snow,spot.p,aa);
		if(spot.tone>0.5) snow=spruce(snow,(spot.p-float2(-9,6))*1.65,aa*1.65);
	}
	else if(spot.key<0.18)
	{
		float2 p=spot.p;
		snow=outcrop(snow,p,7,0.69,aa);
		snow=lerp(snow,float3(227,242,248),edge(rock((p+float2(1,2))*float2(1,1.5)),5.9,aa));
	}
	return snow;
}

// Shore terraces follow the same height field as the shallows. Tiny broken
// wavelets are horizontal even where the foam curls around an island.
float3 reef(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float h=0.63*broad+0.32*medium+0.05*noise(q/10);
	float3 sea=lerp(float3(10,67,99),float3(50,190,171),smoothstep(0.08,0.59,h));
	sea+=float3(75,67,55)*smoothstep(0.51,0.62,h);
	float waves=noise(q*float2(0.064,0.47)+medium*4);
	sea+=float3(58,62,55)*smoothstep(0.76,0.94,waves);
	sea+=float3(52,36,33)*stripe(h-0.565,0.004,0.008)*smoothstep(0.18,0.72,waves);
	sea=lerp(sea,float3(206,246,225),stripe(h-0.623,0.011,0.009));
	sea=lerp(sea,float3(227,199,143)+grit*14,smoothstep(0.621,0.644,h));
	sea=lerp(sea,float3(91,151,84)+grit*24,smoothstep(0.683,0.705,h));
	if(spot.key>0.72)
	{
		float2 u=spot.p;
		sea+=float3(48,59,56)*stripe(length(u*float2(1,1.55))-12.5,0.5,aa);
		sea=outcrop(sea,u,9,0.69,aa);
		sea=outcrop(sea,u-float2(9,3),4.8,0.8,aa);
		if(spot.tone>0.32)
		{
			u+=float2(3,5);
			float r=length(u);
			float a=atan2(u.y,u.x+0.0001)+spot.tone*5+r*0.029;
			float blade=cos(a*7.0);
			float d=r-7-4.8*blade;
			sea=lerp(sea,float3(15,74,63),edge(d,1.0,aa));
			float3 palm=lerp(float3(54,136,67),float3(164,200,82),0.48-0.025*u.y+0.2*sin(a*7));
			sea=lerp(sea,palm+22*smoothstep(0.91,1,blade),edge(d,0,aa));
		}
	}
	return sea+grit*4;
}

// Closest and second-closest fractured plates. The gap controls the width
// of fissures. Each plate has its own tilt and tone, also at oblique seams.
float4 fault(float2 p)
{
	float2 cell=floor(p);
	float nearest=8;
	float second=8;
	float2 residual=0;
	float tone=0;
	[loop]
	for(int y=-1;y<=1;y++)
	{
		[loop]
		for(int x=-1;x<=1;x++)
		{
			float2 k=cell+float2(x,y);
			float2 v=p-k-0.16-0.68*float2(hash(k+3),hash(k+15));
			float d=dot(v,v);
			second=min(second,max(d,nearest));
			if(d<nearest)
			{
				residual=v;
				tone=hash(k+3);
				nearest=d;
			}
		}
	}
	return float4(sqrt(second)-sqrt(nearest),residual,tone);
}

float3 caldera(float2 q,float broad,float medium,float grit,float aa)
{
	float noiseRock=noise(q/4);
	float4 f=fault(q/40+0.21*medium+0.12*noise(q/14)+0.055*noiseRock);
	float heat=smoothstep(0.31,0.68,broad*0.68+medium*0.32);
	float d=f.x*28;
	float3 lava=lerp(float3(41,32,40),float3(79,66,69),0.57*f.w+0.43*medium);
	float bevel=smoothstep(0.4,2.2,d)*(1-smoothstep(2.2,3.6,d));
	lava+=(-11-22*bevel)*(f.y+f.z)+grit*15+9*(noiseRock-0.5);
	lava*=0.63+0.37*smoothstep(0.2,1.8,d);
	lava+=float3(94,17,3)*heat*edge(d,2,5);
	float vein=edge(d+0.59*noiseRock,0.44+heat*1.37,aa*1.15);
	float3 melt=lerp(float3(182,43,13),float3(255,154,37),saturate((heat-0.3)*1.28-0.43*d+0.48*medium));
	lava=lerp(lava,melt,vein*heat);
	return lava+float3(44,53,29)*edge(d,0.27,aa)*heat*heat;
}

// Eroded terraces. Their ragged lips are shaded according to the gradient of
// a height field rather than a fixed stripe direction.
float mesaHeight(float2 q)
{
	return 0.72*noise(q/109)+0.22*noise(q/47)+0.06*noise(q/16);
}

float3 canyon(float2 q,float medium,float grit,float aa,Patch spot)
{
	float h=mesaHeight(q);
	float light=saturate(0.48+63*(mesaHeight(q+float2(0.8,1.4))-h));
	float height=h*6.7+0.08*noise(q/5);
	float band=frac(height);
	float ledge=smoothstep(0,0.29,band);
	float3 stone=lerp(float3(103,44,39),float3(202,106,59),h);
	stone*=0.76+0.24*ledge+0.12*medium+0.11*light;
	stone+=float3(69,40,24)*light*stripe(band-0.34,0.038,0.092);
	stone+=float3(19,14,9)*smoothstep(0.45,0.51,band);
	stone+=float3(15,12,7)*stripe(band-0.72,0.018,0.056)+grit*12;
	float2 u=spot.p;
	if(spot.key>0.34)
	{
		float w=7+6*spot.tone;
		float face=rock(u*float2(1,1.38));
		stone=contact(stone,u-float2(3,6),float2(w+4,w));
		stone=lerp(stone,float3(88,39,32),edge(face,w,aa));
		float top=rock((u+float2(1.2,3.5))*float2(1,1.38));
		float3 cap=float3(193,102,67)-float3(2.1,1.6,1.3)*(u.x+u.y);
		stone=lerp(stone,float3(145,65,43),edge(rock((u+float2(1,1.6))*float2(1,1.38)),w-0.6,aa));
		stone=lerp(stone,cap+grit*12+21*stripe(top-w+2.4,0.55,aa),edge(top,w-1.6,aa));
	}
	return stone;
}

float boxDistance(float2 u,float2 halfSize)
{
	float2 d=abs(u)-halfSize;
	return min(max(d.x,d.y),0)+length(max(d,0));
}

// Broken flagstones and circular floor inlays, swallowed up by moss.
float3 ruins(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float2 r=float2(q.x+q.y*0.18,q.y-q.x*0.18);
	float2 id=floor(r/32);
	float2 u=frac(r/32)*32-16;
	float chip=noise(q/3.4);
	float fracture=hash(id+301);
	float d=-max(boxDistance(u,float2(14.9,14.9)),abs(u.x)+abs(u.y)-26-3*fracture)+chip*1.7;
	float3 pavingStone=lerp(float3(53,77,80),float3(108,125,119),0.49*fracture+0.51*medium);
	pavingStone+=15*grit+14*(chip-0.5)-0.3*(u.x+u.y);
	pavingStone-=stripe(d-1,0.53,aa)*(u.x+u.y)*1.47;
	if(fracture>0.68)
	{
		float radius=length(u);
		float ring=stripe(radius-10,0.78,aa)+stripe(radius-6.8,0.46,aa);
		float motif=stripe(min(abs(u.x),abs(u.y)),1.5,aa)*edge(radius,12,aa);
		pavingStone=lerp(pavingStone,float3(177,153,93),saturate(ring+motif)*0.68);
	}
	float3 stone=lerp(float3(25,43,46),pavingStone,smoothstep(-aa,1.0+aa,d));
	float vines=0.46*broad+0.41*medium+0.13*chip-0.015*min(d,6);
	float3 moss=lerp(float3(37,66,44),float3(119,146,67),saturate(chip*0.67+0.33*medium))+grit*16;
	stone=lerp(stone,moss,smoothstep(0.48,0.535,vines));
	if(spot.key<0.28) stone=outcrop(stone,spot.p,5.5,0.75,aa);
	return stone;
}

float3 autumn(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float3 earth=lerp(float3(74,53,39),float3(174,129,55),broad*0.63+medium*0.37);
	float litter=noise(q/4.3);
	earth+=grit*16+(litter-0.5)*31;
	Patch leaf=scatterAt(q,9);
	float2 v=leaf.p;
	v.x+=v.y*(leaf.tone-0.5);
	if(leaf.key>0.67)
	{
		float a=atan2(v.y,v.x+0.001)+leaf.key*27;
		earth=lerp(earth,lerp(float3(163,59,31),float3(252,180,55),leaf.tone),
			edge(length(v)-0.73*cos(5*a),1.48,aa));
	}
	if(spot.key>0.29)
	{
		float2 u=spot.p;
		float r=length(u);
		float a=atan2(u.y,u.x+0.001);
		a+=spot.tone*43;
		float roughness=1.1*cos(5*a)+1.2*sin(9*a)+4.4*(litter-0.5)+2.9*(noise(u/2.3)-0.5);
		float d=r+roughness;
		earth=contact(earth,u-float2(3,4),float2(17,17));
		float3 dark=float3(99,38,33);
		float3 light=lerp(float3(225,68,31),float3(249,171,48),spot.tone);
		float crowns=min(length(u+float2(5.1,4)),min(length(u-float2(5,0)),length(u-float2(-2,6))));
		float foliage=crowns+roughness*0.61;
		float tier=smoothstep(0,2,12-d)+0.64*edge(foliage,5.9,0.9)+0.46*edge(d,5.6,0.9);
		float3 maple=lerp(dark,light,saturate(0.38*tier-0.027*dot(u,float2(0.8,1))+0.18*litter));
		maple+=float3(40,29,12)*stripe(foliage-4.9,0.67,aa);
		earth=lerp(earth,maple+grit*13,edge(d,13.5,aa));
	}
	return earth;
}

// Semi-transparent lake ice. Show subsurface bubbles and a second, displaced
// highlight on the upper lip of the cracks.
float3 frozenLake(float2 q,float broad,float medium,float grit,float aa)
{
	float jag=noise(q/12)+0.33*noise(q/4);
	float4 f=fault(q/90+0.082*medium+0.026*jag);
	float3 lake=lerp(float3(20,67,104),float3(96,186,214),0.38*f.w+0.38*broad+0.24*medium);
	float streak=noise(float2((q.x+q.y*0.47)*0.43,q.y*0.018));
	lake+=float3(27,22,17)*(streak-0.4)+grit*8;
	float frost=smoothstep(0.46,0.85,0.58*broad+0.23*medium+0.19*jag);
	lake=lerp(lake,float3(193,220,231),frost*0.52);
	float depth=f.x*50;
	lake+=float3(30,21,14)*edge(depth,4,7);
	lake=lerp(lake,float3(19,64,97),0.77*edge(depth,1.6,aa+0.52));
	lake=lerp(lake,float3(211,242,245),0.87*stripe(depth-1.62+0.95*f.y,0.71,aa));
	Patch bubbles=scatterAt(q,17);
	if(bubbles.key<0.15)
	{
		float2 v=bubbles.p;
		lake+=float3(44,39,29)*(stripe(length(v)-1.9,0.44,aa)+edge(length(v-float2(2,3)),0.86,aa));
	}
	return lake;
}

float3 crater(float3 dust,float2 u,float size,float aa,float rough)
{
	u/=size;
	float d=length(u)+rough*0.043;
	float lit=dot(u,float2(0.53,0.84));
	float inner=edge(d,0.82,0.12+aa/size);
	float rim=edge(d,1,0.2+aa/size)-inner;
	float floorShade=0.59+0.48*lit+0.12*edge(d,0.47,0.12);
	dust*=lerp(1,floorShade,inner);
	dust+=rim*float3(41,39,36)*(0.62-1.46*lit);
	return dust;
}

float3 lunar(float2 q,float broad,float medium,float grit,float aa)
{
	float ejecta=noise(q/8);
	float3 grey=lerp(float3(54,56,69),float3(154,149,141),0.54*broad+0.35*medium+0.11*ejecta);
	grey+=grit*17;
	Patch big=scatterAt(q,113);
	Patch small=scatterAt(q+92,37);
	Patch pit=scatterAt(q,15);
	if(big.key>0.24) grey=crater(grey,big.p,23+big.tone*6,aa,ejecta-0.5);
	if(small.key>0.65) grey=crater(grey,small.p,5+small.tone*4,aa,ejecta-0.5);
	if(pit.key>0.79) grey=crater(grey,pit.p,1.7+pit.tone*1.5,aa,0);
	if(pit.key<0.04) grey=outcrop(grey,pit.p,2.6,0.94,aa);
	return grey;
}

// A rusted tank lid with an inspection hatch, studs and alternating hazard paint.
float3 drum(float3 mud,float2 p,float aa)
{
	float r=length(p);
	mud=contact(mud,p-float2(2,4),float2(14,13));
	float hatch=edge(length(p+float2(3,3)),2.6,aa);
	float bolt=min(abs(p.x),abs(p.y));
	float label=stripe(p.y-2,2.4,aa)*edge(r,8,aa);
	float3 iron=lerp(float3(69,52,40),float3(154,113,70),saturate(0.54-0.047*(p.x+p.y)));
	iron*=1-0.52*(stripe(r-8.7,0.76,aa)+hatch);
	iron+=stripe(r-10.25,0.67,aa)*31;
	iron+=stripe(r-7.1,0.84,aa)*stripe(bolt,0.76,aa)*62;
	float3 tape=lerp(float3(43,40,35),float3(223,171,53),stripe(frac((p.x+p.y)/6)-0.5,0.23,aa/6));
	iron=lerp(iron,tape,label);
	mud=lerp(mud,float3(33,37,30),edge(r,12,aa));
	return lerp(mud,iron,edge(r,10.8,aa));
}

float3 sludge(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float film=noise(q/9);
	float h=0.51*broad+0.32*medium+0.17*film;
	float3 mud=lerp(float3(44,39,33),float3(112,91,58),saturate(h+0.15*grit));
	float3 liquid=lerp(float3(22,57,46),float3(123,163,38),smoothstep(0.19,0.51,h));
	liquid+=float3(48,56,10)*stripe(h-0.46,0.008,0.016);
	mud=lerp(liquid,mud,smoothstep(0.472,0.51,h));
	Patch bubble=scatterAt(q,18);
	if(bubble.key<0.31 && h<0.51)
	{
		float r=length(bubble.p);
		float3 foam=float3(130,193,58)-bubble.p.y*18;
		foam+=stripe(r-2.1,0.47,aa)*41;
		mud=lerp(mud,foam,0.78*edge(r,2.8,aa)*edge(h,0.46,0.04));
	}
	if(spot.key<0.19) mud=drum(mud,spot.p,aa);
	else if(spot.key>0.83) mud=outcrop(mud,spot.p,8,0.57,aa);
	return mud+grit*10;
}

float3 prism(float3 stone,float2 p,float aa,float warmth)
{
	float x=abs(p.x);
	float d=max(max(x-3.8,1.32*x-p.y-11.8),max(p.y-7,0.7*x+p.y-8.4));
	float facet=0.35+0.38*edge(p.x,-0.75,aa)+0.21*edge(p.y,0.66*x-6.2,aa);
	float3 color=lerp(float3(60,25,98),float3(202,137,247),facet);
	color+=float3(21,39,37)*(stripe(d+0.6,0.48,aa)+stripe(p.x+0.73,0.39,aa));
	stone=lerp(stone,float3(40,24,58),edge(d,1,aa));
	return lerp(stone,color*warmth,edge(d,0,aa));
}

float3 geode(float2 q,float broad,float medium,float grit,float aa,Patch spot)
{
	float4 f=fault(q/24+0.32*broad+0.11*noise(q/13));
	float3 slate=lerp(float3(31,24,54),float3(95,77,117),0.42*broad+0.42*f.w+0.16*medium);
	slate+=grit*12-(f.y+f.z)*18;
	slate*=0.54+0.46*smoothstep(0,0.13,f.x);
	slate+=float3(47,26,62)*edge(f.x,0.055,0.054)*smoothstep(0.41,0.76,medium);
	if(spot.key>0.46)
	{
		float2 p=spot.p;
		slate=contact(slate,p-float2(1,7),float2(15,7));
		slate=prism(slate,float2(p.x-0.57*p.y-6,p.y-5)*1.42,aa*1.42,0.87);
		slate=prism(slate,float2(p.x+0.4*p.y+5,p.y-4)*1.21,aa*1.21,0.99);
		slate=prism(slate,float2(p.x-0.14*p.y,p.y),aa,1.12);
		slate=outcrop(slate,p-float2(4,8),3.9,0.62,aa);
	}
	return slate;
}

// One selection per draw. Keep the route readable over both bright snow and
// dark volcanic rock. Decorations are entirely separate from tower placement.
float3 landscape(float2 p,float dist,float border,float grain,float aa,Patch spot)
{
	float2 q=p+float2(seed%133,seed%197)*8.0;
	float broad=noise(q/109);
	float medium=noise(q/36+broad*1.3);
	float grit=0.53*grain+0.47*noise(q/2.5)-0.5;
	float3 result=0;
	switch(biome)
	{
		case 0:
		case 12:
		{
			float3 lawn=field(p,dist,border,grain,aa);
			if(biome==12)
			{
				Patch bud=scatterAt(q,11);
				if(bud.key>0.64)
				{
					float a=atan2(bud.p.y,bud.p.x+0.001);
					float bloom=edge(length(bud.p),1.84+0.45*cos(a*5),aa);
					float3 petal=bud.tone<0.65?float3(221,70,48):float3(238,219,166);
					lawn=lerp(lawn,petal,bloom);
					lawn=lerp(lawn,float3(255,193,57),edge(length(bud.p),0.76,aa));
				}
			}
			result=lawn;
			break;
		}
		case 1: result=dunes(q,broad,medium,grit,aa,spot); break;
		case 2: result=glacier(q,broad,medium,grit,aa,spot); break;
		case 3: result=reef(q,broad,medium,grit,aa,spot); break;
		case 4: result=caldera(q,broad,medium,grit,aa); break;
		case 5: result=canyon(q,medium,grit,aa,spot); break;
		case 6: result=ruins(q,broad,medium,grit,aa,spot); break;
		case 7: result=autumn(q,broad,medium,grit,aa,spot); break;
		case 8: result=frozenLake(q,broad,medium,grit,aa); break;
		case 9: result=lunar(q,broad,medium,grit,aa); break;
		case 10: result=sludge(q,broad,medium,grit,aa,spot); break;
		default: result=geode(q,broad,medium,grit,aa,spot); break;
	}
	return result*(0.76+0.24*smoothstep(17,31,dist));
}

// Distance to the union keeps the verge continuous at crossings and hairpins.
// Along and lateral refer to the closest section, solely for the surface paint.
float3 paving(float3 ground,float2 p,float d,float along,float side,float endcap,float2 outward,float grain,float aa)
{
	float chips=noise(p*0.74);
	float grit=noise(p*0.195);
	float seam=abs(frac((along+8)/28)-0.5)*28;
	float crack=stripe(seam,0.28,aa);
	float pebble=7*(grit-0.5)+10*(chips-0.5)+9*(grain-0.5);
	float light=-dot(outward,float2(0.48,0.88));
	float cast=edge(d,19.4-light*1.9,2.2);
	ground*=1-0.43*cast;
	float3 gravel=float3(98,81,59)+pebble*3;
	ground=lerp(ground,gravel,edge(d+2.7*(grit-0.5)+1.6*(chips-0.5),18.5,aa+0.25));
	float3 rim=float3(89,80,70)+pebble*0.87;
	rim+=float3(60,62,62)*edge(d,16.6,aa);
	rim+=35*light*stripe(d-16.5,0.59,aa);
	rim+=float3(63,59,46)*stripe(d-15.3,0.82,aa);
	rim+=float3(7,6,5)*hash(floor((along+22)/28).xx);
	rim*=1-crack*0.35*smoothstep(0,3,endcap);
	rim*=1-stripe(d-13.9,0.54,aa)*0.51;
	float pattern=abs(frac((along+6)/112)-0.5)*112;
	float reflectors=edge(pattern,4.2,aa)*stripe(d-15.1,0.96,aa)*smoothstep(1,4,endcap);
	rim=lerp(rim,float3(253,184,65),reflectors);
	ground=lerp(ground,rim,edge(d,17.45,aa));
	float broad=noise(p/42);
	float tile=hash(floor((along+22)/28).xx+535);
	float3 slab=lerp(float3(170,137,99),float3(222,191,144),0.33+0.5*broad+0.17*tile);
	slab+=pebble;
	float tire=stripe(abs(side)-6.6,1.95,1.24);
	slab-=float3(16,14,11)*tire*(0.62+0.38*grit);
	slab-=float3(22,19,15)*crack*smoothstep(0,3,endcap);
	slab-=float3(39,32,25)*smoothstep(10.6,13.8,d);
	slab+=float3(37,39,33)*stripe(d-11.8,0.48,aa)*(0.61+0.39*chips);
	float turn=frac(along/56)*56-28;
	float arrow=stripe(turn+abs(side)*0.87-1.8,0.95,aa)*edge(abs(side),4.6,aa);
	slab=lerp(slab,float3(97,73,49),arrow*0.71*smoothstep(3,12,endcap));
	float3 result=lerp(ground,slab,edge(d,13.5,aa));

	if(scale<1)
	{
		result=lerp(ground,float3(234,191,125),edge(d,13.8,aa));
	}

	return result;
}

// Cull distant spans cooperatively, including long user-drawn routes. The minimum
// uses stable path order so intersections stay identical on successive bakes.
groupshared uint mask[32];

[numthreads(16,16,1)]
void Terrain(uint3 id : SV_DispatchThreadID,uint3 block : SV_GroupID,uint slot : SV_GroupIndex)
{
	const float2 offset=scale<1?float2(29,2)*3:0;
	float2 groupCenter=(float2(block.xy)*16+8-offset)/scale;
	float reach=62+11.4/scale;

	if(slot<32) mask[slot]=0;
	GroupMemoryBarrierWithGroupSync();

	for(uint i=slot;i<count;i+=256)
	{
		Span s=paths[i];
		float2 delta=groupCenter-s.start;
		delta-=s.axis*clamp(dot(delta,s.axis),0,s.length);
		if(dot(delta,delta)<=reach*reach) InterlockedOr(mask[i>>5],1u<<(i&31));
	}

	GroupMemoryBarrierWithGroupSync();
	if(any(id.xy>=extent)) return;
	float2 p=(float2(id.xy)+0.5-offset)/scale;
	// Test the whole decoration against the road. Testing the shaded pixel
	// alone would leave half a tree or a palm sticking out of the asphalt.
	float2 shift=float2(seed%133,seed%197)*8.0;
	Patch spot=scatterAt(p+shift,64);
	float2 center=spot.anchor-shift;
	float2 margin=min(center,float2(720,480)-center);
	float clearance=min(margin.x,margin.y);
	float separation=10000;
	float closest=10000, next=10000;
	float along=0, side=0, cap=0;
	float2 radial=0;

	for(uint word=0;word<(count+31)/32;word++)
	{
		uint bits=mask[word];

		[loop]
		while(bits!=0)
		{
			uint bit=firstbitlow(bits);
			bits&=bits-1;
			Span s=paths[word*32+bit];
			float2 toCenter=center-s.start;
			toCenter-=s.axis*clamp(dot(toCenter,s.axis),0,s.length);
			separation=min(separation,dot(toCenter,toCenter));
			float2 delta=p-s.start;
			float t=clamp(dot(delta,s.axis),0,s.length);
			float2 v=delta-t*s.axis;
			float z=dot(v,v);

			if(z<closest)
			{
				next=closest;
				closest=z;
				along=s.offset+t;
				side=dot(v,float2(-s.axis.y,s.axis.x));
				cap=min(t,s.length-t);
				radial=v;
			}
			else
			{
				next=min(next,z);
			}
		}
	}

	float d=sqrt(closest);
	cap=min(cap,max(0,sqrt(next)-5));
	float aa=0.61/scale;
	float2 uv=(float2(id.xy)+0.5)/float2(extent);
	float2 limits=min(uv,1-uv)*float2(extent)/scale;
	float border=min(limits.x,limits.y);
	float grain=hash(floor(p*1.8));
	float safeRadius=spot.radius+18.5;
	if(clearance<spot.radius || separation<safeRadius*safeRadius) spot.p=1000;
	float3 color=landscape(p,d,border,grain,aa,spot);

	if(d<25) color=paving(color,p,d,along,side,cap,radial/max(d,0.001),grain,aa);

	float2 corner=uv*2-1;
	float shade=(1.065-0.123*dot(corner,corner))*(0.88+0.12*smoothstep(0,38,border));
	float3 shaded=color*shade+float3(2,4,7)*(1-shade);
	surface[origin+id.xy]=float4(saturate(shaded/255.0),1);
}
