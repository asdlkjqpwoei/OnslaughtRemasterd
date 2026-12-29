// Emitter and particle layouts mirror 48 and 64 byte structured-buffer strides.
// Only the normalized expansion reads the damage deadline. Cooling, turbulence,
// light and debris are functions of visual time and do not feed back into play.
struct Source { float2 center; float age; float radius; float3 color; uint mode; float4 motion; };
struct Instance { float2 center; float2 size; float2 axis; float kind; float alpha; float4 color; float4 motion; };
StructuredBuffer<Source> sources : register(t0);
RWStructuredBuffer<Instance> outputBuffer : register(u0);
StructuredBuffer<Instance> particles : register(t1);
cbuffer View : register(b0) { float2 extent; float scale; float padding; };

static const uint Impact=4, Fire=5, Gas=6, Nucleus=7, Plasma=8, Wave=9, Gravity=10;

float random01(uint x)
{
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	return (x ^ (x >> 16)) / 4294967296.0;
}

[numthreads(16,1,1)]
void Emit(uint3 group : SV_GroupID, uint slot : SV_GroupIndex)
{
	Source e = sources[group.x];
	uint index = group.x * 16 + slot;
	uint seed = asuint(e.motion.z + 13.0) ^ (slot * 73856093u);
	float r = random01(seed);
	float q = random01(seed + 123u);
	float angle = (slot + r) * 0.418879 + e.motion.z;
	float2 axis = float2(cos(angle), sin(angle));
	float age = saturate(e.age);
	float radius = e.radius * scale;
	float fade = (1 - age) * (1 - age);
	Instance p;
	p.color = float4(e.color,1);
	p.axis = axis;
	p.center = e.center;
	p.size = radius;
	p.alpha = fade;
	p.kind = 0;
	p.motion = float4(e.motion.xyz,age);
	if (e.mode >= Impact)
	{
		float size = radius * lerp(min(1,5.0/e.radius),1.0,e.motion.y);
		float seconds = e.motion.x;
		if (slot == 0)
		{
			p.axis = float2(1,0);
			p.size = e.mode == Gravity ? radius * e.motion.y * e.motion.w : size;
			p.kind = e.mode;
			p.alpha = e.motion.w;
		}
		else if (e.mode == Gravity)
		{
			float orbit = frac(seconds*(0.6+q*0.28)+r);
			float theta = angle + seconds * 2.5 + 2.6*orbit*orbit;
			float2 radial = float2(cos(theta),sin(theta));
			p.center += radius * (1-0.89*orbit) * radial * e.motion.y * e.motion.w;
			p.axis = float2(-radial.y,radial.x);
			p.size = float2(scale*(2.5+r*4),scale*(0.5+q));
			p.alpha = 0.8*sin(3.14159*orbit) * e.motion.w * e.motion.y;
			p.color.rgb = lerp(float3(0.36,0.51,1),float3(1,0.76,0.43),q);
			p.kind = 3;
		}
		else if (e.mode == Gas || e.mode == Fire)
		{
			// Lift hot flecks above the flame and let condensation roll outwards.
			bool vapor = e.mode == Gas;
			float t = frac(r+seconds*(vapor?0.48:1.1));
			p.center += size * (axis*(0.15+0.45*q) + float2(0.08*sin(11*t+angle),0.16-0.59*t));
			p.size = vapor ? (1+q*2.5)*scale : float2(1.0+q*2.3,0.84)*scale;
			p.axis = float2(0.25,-0.968);
			p.alpha = sin(3.14159*t)*(1-age)*e.motion.y*(vapor?0.44:0.96);
			p.color.rgb = vapor ? float3(0.55,1,0.4) : float3(1,0.69,0.17);
			p.kind = vapor ? 2 : 3;
		}
		else
		{
			float t = saturate(seconds/(0.28+q*0.48));
			float travel = (1-(1-t)*(1-t))*(0.54+r*0.47);
			p.center += radius * (axis * travel + float2(0, 0.17*t*t));
			p.size = float2(max(1, radius*(0.021+q*0.082)*(1-t)),scale*(0.86+0.96*r));
			p.alpha = (1-t);
			p.color.rgb = lerp(e.color,float3(1,0.97,0.8),r*0.7);
			p.kind = 3;
		}
	}
	else if (e.mode == 0)
	{
		p.center += radius * (axis*q*(0.08+age*0.55)-float2(0,age*age*0.85));
		p.size *= (0.28+age)*(0.75+q*0.35);
		p.alpha = slot < 4 ? (0.36+r*0.12)*fade : 0;
		p.color.rgb = lerp(float3(1,0.66,0.29),e.color,saturate(age*6));
		p.kind = 1;
	}
	else if (slot == 0)
	{
		p.size *= 0.54 + age * 0.93;
		p.alpha = 0.74 * fade;
	}
	else
	{
		float t = saturate(age*(1.2+1.4*q));
		float travel = (1-(1-t)*(1-t))*(0.28+r*0.68);
		p.center += radius*(axis*travel+float2(0,0.24*t*t));
		p.size = float2(max(scale,radius*(0.032+q*0.11)*(1-t)),(0.6+0.85*r)*scale);
		p.alpha = (1-t) * (e.mode == 1 ? 1.0 : 0.55);
		p.color.rgb = lerp(e.color,float3(1,1,0.8),0.5*q);
		p.kind = 3;
	}
	if (p.alpha < 0.002) p.size = 0;
	outputBuffer[index] = p;
}

struct Pixel
{
	float4 pos : SV_Position;
	float2 uv : TEXCOORD0;
	nointerpolation float4 color : COLOR0;
	nointerpolation float kind : TEXCOORD1;
	nointerpolation float4 motion : TEXCOORD2;
};

Pixel Expand(uint vertex : SV_VertexID, uint id : SV_InstanceID)
{
	Instance p = particles[id];
	float2 uv = float2(vertex & 1,(vertex >> 1) & 1)*2-1;
	float2 offset = p.size * uv;
	float2 xy = p.center + p.axis*offset.x + float2(-p.axis.y,p.axis.x)*offset.y;
	Pixel v;
	v.pos = float4(xy/extent*float2(2,-2)+float2(-1,1),0,1);
	v.uv = uv;
	v.color = float4(p.color.rgb,p.alpha);
	v.kind = p.kind;
	v.motion = p.motion;
	return v;
}

float hash21(float2 cell)
{
	float3 p = frac(cell.xyx * float3(0.1031,0.11369,0.13787));
	p += dot(p, p.yzx+19.19);
	return frac((p.x+p.y)*p.z);
}

float cloud(float2 v)
{
	float2 i=floor(v), u=frac(v);
	u=u*u*(3-2*u);
	return lerp(lerp(hash21(i),hash21(i+float2(1,0)),u.x),
		lerp(hash21(i+float2(0,1)),hash21(i+1),u.x),u.y);
}

float band(float d,float center,float width)
{
	return 1-smoothstep(0,width,abs(d-center));
}

// Premultiplied smoke and an independent emissive term share one draw call.
float4 Field(Pixel p,float d)
{
	float2 v=p.uv;
	float age=p.motion.w;
	float t=p.motion.x;
	float phase=p.motion.z;
	float edge=1-smoothstep(0.95,1,d);
	float cooling=1-age;
	float flash=exp2(-6*t);
	float3 tint=p.color.rgb;
	uint mode=(uint)p.kind;
	float4 result=float4(0,0,0,0);
	if (mode==Gravity)
	{
		float2 plane=float2(v.x+0.24*v.y,v.y-0.24*v.x);
		float a=atan2(plane.y,plane.x+0.00001);
		float angle=a-2.55*t+6.9*d;
		float ribbons=pow(saturate(0.49+0.5*cos(4*angle+0.29*sin(7*angle+8*d))),3);
		float dusk=band(d,0.46,0.49);
		float disk=length(plane*float2(0.96,2.45));
		float contour=band(disk,0.56,0.33);
		float filaments=0.25+0.75*cloud(float2(disk*33,cos(a)*2+2.1*t));
		float light=saturate(0.44-0.55*plane.x+0.20*sin(angle*3));
		float3 glint=lerp(float3(0.22,0.50,1),float3(1,0.57,0.16),light);
		float3 color=dusk*(0.11+ribbons*0.45)*float3(0.21,0.29,0.72);
		color+=glint*contour*filaments*1.32;
		color+=band(d,0.225,0.065)*float3(0.45,0.47,0.9);
		color+=band(d,0.208,0.021)*float3(0.98,0.90,0.76);
		color*=smoothstep(0.18,0.21,d);
		float dark=(1-smoothstep(0.26,1,d))*0.78+0.21*contour;
		dark=lerp(0.99,dark,smoothstep(0.18,0.23,d));
		result=float4(color,dark)*p.color.a*edge;
	}
	else if(mode==Wave || mode==Plasma)
	{
		float a=atan2(v.y,v.x+0.00001);
		float electrical=0.016*sin(13*a+11*t)+0.009*sin(28*a-17*t);
		float arc=band(d+electrical,0.88-0.12*age,0.033);
		float inner=band(d,0.57+0.18*sin(t*7),0.12);
		float3 main=mode==Wave?float3(0.74,1,0.19):lerp(float3(0.55,0.95,1),tint,0.79);
		float3 aura=mode==Wave?float3(0.14,0.68,1):lerp(float3(0.51,0.24,1),tint,0.39);
		float3 light=main*(0.08+0.22*inner+0.29*arc)+aura*(0.22+0.19*sin(18*d-10*t));
		float angle=a-1.35*t;
		float corona=pow(saturate(0.5+0.5*sin(6*angle+4*d+0.22*sin(29*a+13*t))),6);
		light+=main*corona*band(d,0.69,0.28)*0.29;
		light+=main*band(d,0.965,0.021)*0.92;
		light+=float3(0.87,0.98,1)*flash*max(0,1-1.5*d);
		result=float4(light,0.14)*edge*cooling*cooling;
	}
	else
	{
		float2 st=v*3.4+phase;
		st.y+=t*(mode==Fire?2.9:0.45);
		float n=cloud(st+float2(0,t*0.5))*0.58+cloud(st*2.24+float2(t,phase))*0.30+cloud(st*5.2)*0.12;
		float r=d+0.44*(n-0.5);
		if(mode==Gas)
		{
			float mist=saturate((1-r)*1.44)*(0.22+0.57*n);
			float density=(mist+0.14*band(r,0.77,0.15))*cooling*edge;
			float3 color=lerp(float3(0.03,0.30,0.18),float3(0.64,1.0,0.36),smoothstep(0.2,0.86,n));
			float rim=band(d,0.94,0.028)*cooling*0.37;
			result=float4(color*density+float3(0.38,1,0.51)*rim,density*0.78);
		}
		else if(mode==Fire)
		{
			float core=saturate(1.16-r*1.34-0.34*age+0.24*v.y);
			float heat=saturate(core*1.24+0.8*(n-0.5));
			float3 flame=lerp(float3(0.51,0.04,0.02),float3(1,0.32,0.015),smoothstep(0,0.5,heat));
			flame=lerp(flame,float3(1,0.96,0.51),smoothstep(0.48,1,heat));
			float density=smoothstep(0.1,0.52,core)*cooling*edge;
			result=float4(flame*density,density*0.77);
		}
		else
		{
			bool heavy=mode==Nucleus;
			float pressure=band(d,0.955,0.036)*saturate(1-t*1.7);
			float soot=band(r,0.55+0.12*age,0.38)*edge;
			float rolling=band(r,0.37+0.21*age,0.29);
			float heat=saturate(1-r*1.27+0.8*(n-0.5)-age);
			float3 smoke=lerp(float3(0.10,0.14,0.18),float3(0.42,0.35,0.28),n);
			float3 color=soot*smoke*0.6;
			float3 fire=lerp(tint,float3(1,0.97,0.64),smoothstep(0.33,0.91,heat));
			color+=fire*(1.1*heat+0.35*rolling)*(heavy?1.2:1.0)*cooling*edge;
			color+=float3(1,0.92,0.73)*(pressure*0.88+flash*max(0,1-1.45*d));
			if (heavy)
			{
				color+=float3(1,0.33,0.02)*(band(d,0.7,0.06)*cooling+0.5*rolling);
			}
			result=float4(color,saturate(0.43*soot+0.52*heat))*cooling*cooling;
		}
	}
	return result;
}

float4 Shade(Pixel p) : SV_Target
{
	float distance2=dot(p.uv,p.uv);
	clip(1-distance2);
	if(p.kind>=4) return Field(p,sqrt(distance2));
	float soft=saturate(1-distance2);
	float shape=p.kind==2?1-smoothstep(0,0.35,abs(distance2-0.65))
				: p.kind==3?soft:soft*soft*soft;
	float energy=p.color.a*shape;
	return float4(p.color.rgb*energy,p.kind==1?energy:0);
}
