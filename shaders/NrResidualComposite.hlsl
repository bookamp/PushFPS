#include "HdrColor.hlsli"
#include "NrProtection.hlsli"
#include "NrCorrection.hlsli"
Texture2D<float4> baseTex:register(t0);
Texture2D<float4> nrInput:register(t1);
Texture2D<float4> nrFinal:register(t2);
RWTexture2D<float4> outputTex:register(u0);
cbuffer Params:register(b0){
    float total;float darken;float brighten;float color;float luminance;float protectionEnabled;float featherPixels;float unused;float4 regions[4];
    float correctionEnabled;float hueProtection;float chromaProtection;float highlightProtection;
    float localCompression;float temporalStability;float correctionAutomatic;float correctionPad;
    float neutralProtection;float colorRetention;float luminanceRetention;float shadowProtection;
    float stackLimit;float stackDetail;float stackStrength;float residualStack;
    float outputEncodeMode;float outputDitherStep;
    float fineEnabled;float fineMaxBrighten;float fineMaxDarken;float fineHue;
    float fineMaxChroma;float fineShadows;float fineMidtones;float fineHighlights;
    float fineTone;float fineTexture;float fineClarity;float fineRadius;
    float fineDarkHalo;float fineBrightHalo;
    // The engine's block is 56 floats (bytes 0..223), so PushFPS's four start on a 16-byte boundary at
    // float 56 = engine::kPushShapeConstantOffset. Never put anything between: it would move them past
    // the root constants the pass is created with (kNrResidualConstantCount).
    float4 pushShapeParams; // PushFPS fine-tuning (pipeline/PushEnhanceShape.h): zeros = off, see PushShapeDelta below
}

#include "NrFineTune.hlsli"

void WriteNrOutput(uint2 pos, float4 value) {
    [branch] if (outputEncodeMode > 1.5) {
        outputTex[pos] = float4(HdrEncodePq(value.rgb) + OutputDither(pos, outputDitherStep), value.a);
    } else if (outputEncodeMode > 0.5) {
        const float3 c = max(value.rgb, 0);
        const float3 srgb = select(c <= 0.0031308, c * 12.92, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
        outputTex[pos] = float4(srgb + OutputDither(pos, outputDitherStep), value.a);
    } else {
        outputTex[pos] = value;
    }
}

float StackDetailWeight(int2 p, int2 last, float center) {
    const float4 neighbors = float4(
        dot(nrInput[int2(max(p.x - 1, 0), p.y)].rgb, kNrFineTuneLuma),
        dot(nrInput[int2(min(p.x + 1, last.x), p.y)].rgb, kNrFineTuneLuma),
        dot(nrInput[int2(p.x, max(p.y - 1, 0))].rgb, kNrFineTuneLuma),
        dot(nrInput[int2(p.x, min(p.y + 1, last.y))].rgb, kNrFineTuneLuma));
    const float4 contrast = abs(neighbors - center) / max(max(abs(neighbors), abs(center)), 0.0625);
    return smoothstep(0.02, 0.20, max(max(contrast.x, contrast.y), max(contrast.z, contrast.w)));
}

// The inexpensive layer reuses the upstream layer's perceptual change.
// Its input resources and soft limits follow the 2.2.3 residual-layer path.
float3 StackNrResidual(float3 base, float3 original, int2 pixel, int2 last, bool hdr) {
    if (stackStrength == 0 || !all(isfinite(base)) || !all(isfinite(original)) || all(base == original))
        return base;

    const float unit = NrUnit(hdr);
    const float ceiling = NrCeiling(max(base, original), hdr);
    const float limitL = hdr ? pow(ceiling, 1.0 / 3.0) : 1;
    const float3 originalLab = NrLinearToLab(original / unit);
    const float3 baseLab = NrLinearToLab(base / unit);
    const float3 residual = baseLab - originalLab;
    float detailWeight = 1;
    [branch] if (stackDetail > 0)
        detailWeight = lerp(1, StackDetailWeight(pixel, last, dot(original, kNrFineTuneLuma)), stackDetail);
    float dL = residual.x * (residual.x < 0 ? darken : brighten) * stackStrength * 0.65 * detailWeight;
    float2 dC = residual.yz * color * stackStrength * 0.45 * detailWeight;
    const float lumaKnee = lerp(0.18, 0.06, saturate(stackLimit));
    dL *= NrSoftScale(abs(dL), lumaKnee, lumaKnee);
    const float chroma = length(baseLab.yz);
    const float chromaKnee = lerp(0.014 + 0.18 * chroma, 0.005 + 0.08 * chroma, saturate(stackLimit));
    dC *= NrSoftScale(length(dC), chromaKnee, chromaKnee * 1.5);

    float newL = baseLab.x;
    if (dL < 0 && baseLab.x > 0) {
        newL = baseLab.x / (1 + (-dL) / max(baseLab.x, 1e-4));
    } else if (dL > 0 && baseLab.x < limitL) {
        const float room = limitL - baseLab.x;
        newL = limitL - room / (1 + dL / max(room, 1e-4));
    }
    float2 newC = baseLab.yz * (newL / max(baseLab.x, 1e-4)) + dC;
    if (chroma > 1e-4) {
        const float2 hue = baseLab.yz / chroma;
        const float lock = smoothstep(0, 0.025, chroma) * 0.75;
        newC = lerp(newC, hue * max(dot(newC, hue), 0), lock);
    }
    float3 result = NrMapLab(float3(newL, newC), ceiling, hdr, limitL) * unit;
    [branch] if (fineEnabled > 0.5) {
        const float scale = stackStrength * 0.65 * detailWeight;
        const float3 delta = base - original;
        const float sourceDelta = dot(min(delta, 0) * darken + max(delta, 0) * brighten, kNrFineTuneLuma) * scale;
        result = NrShapeLook(base, result, hdr, pixel, last, sourceDelta, scale, true);
        result = NrLimitLook(base, result, hdr, fineMaxBrighten, fineMaxDarken, fineMaxChroma);
    }
    return hdr ? result : max(0, result);
}

// Extrapolating a negative linear-light residual can cross zero even when
// both input images contain shadow detail. Continue below the unboosted
// endpoint with a positive, tangent-matched curve instead of hard clipping.
// Identity and 0..1 mixing remain exact. Signed HDR gamut components remain
// signed; this is a residual-strength safeguard, not an input/output gamma.
float shadowSafe(float base,float rawDelta,float requestedDelta){
    float anchorDelta=min(rawDelta,0.0);
    float anchor=base+anchorDelta;
    if(base>=0&&anchor>0&&requestedDelta<anchorDelta)
        return anchor/(1.0+(anchorDelta-requestedDelta)/anchor);
    return base+requestedDelta;
}
// PushFPS fine-tuning of the change (pipeline/PushEnhanceShape.h, which holds the same maths as the
// reference the tests compare against). pushShapeParams (four constants after the engine's fine-tune block) carries it: w = 1 when there is any,
// x = shadows + 256 midtones + 65536 highlights, y = hue + 256 maxBrighten + 65536 maxDarken, whole
// percentages. Every other caller passes zeros there and gets exactly the code path it always had.
float PushPerceptual(float y,bool hdr){return pow(max(y,0.0)/(hdr?203.0/80.0:1.0),1.0/2.2);}
float PushLinear(float p,bool hdr){return pow(max(p,0.0),2.2)*(hdr?203.0/80.0:1.0);}
// Before the layer's own strength: the change scaled by the picture's tonal range, and the part of
// its colour change that turns the hue scaled by the hue value.
float3 PushShapeDelta(float3 base,float3 delta,uint zones,uint more,bool hdr){
    const float3 k=float3(0.2126,0.7152,0.0722);
    float shadows=float(zones&255)/100.0,midtones=float((zones>>8)&255)/100.0,highlights=float((zones>>16)&255)/100.0;
    uint hue=more&255;
    float yb=dot(base,k);
    float t=saturate(PushPerceptual(yb,hdr));
    delta*=shadows*(1-t)*(1-t)+midtones*2*t*(1-t)+highlights*t*t;
    if(hue!=100){
        float dy=dot(delta,k);float3 dc=delta-dy;
        float3 cb=base-yb;float len=length(cb);
        float weight=smoothstep(0.02,0.10,len/max(abs(yb),1e-4));
        if(len>1e-6&&weight>0){
            float3 dir=cb/len;float along=dot(dc,dir);
            dc=along*dir+(dc-along*dir)*(1.0+(float(hue)/100.0-1.0)*weight);
            delta=dy+dc;
        }
    }
    return delta;
}
// After the layer's own strength: the soft limits on brightening and darkening. The change in the
// pixel's brightness is limited to limit*tanh(change/limit), on the perceptual scale, and the whole
// change is scaled to match. Two things are written out here on purpose:
// - tanh, from exp with its argument clamped: with the intrinsic, the test on Windows' software
//   renderer passed a 5 % limit by 14 % (it was given arguments up to 20), and exp-based versions
//   of it overflow for large arguments;
// - the scale. The exact one divides by the change in luminance, so where brightness hardly changes
//   but colour does it would multiply pow's rounding by thousands. There the scale that is right to
//   first order is used, which is well conditioned, and the two are blended in between.
float3 PushCapDelta(float3 base,float3 delta,uint more,bool hdr){
    const float3 k=float3(0.2126,0.7152,0.0722);
    float yb=dot(base,k),dy=dot(delta,k);
    float cap=float(dy>0?(more>>8)&255:(more>>16)&255)/100.0;
    if(cap<=0||abs(dy)<=1e-7)return delta;
    float pb=PushPerceptual(yb,hdr),change=abs(PushPerceptual(yb+dy,hdr)-pb);
    float x=change/cap;
    float keep=x<0.1?1.0-x*x/3.0+2.0*x*x*x*x/15.0:(1.0-2.0/(exp(2.0*min(x,10.0))+1.0))/max(x,0.1);
    float blend=smoothstep(0.01,0.03,change);
    if(blend>0){
        float limited=(dy>0?1.0:-1.0)*change*keep;
        keep=lerp(keep,saturate((PushLinear(pb+limited,hdr)-yb)/dy),blend);
    }
    return delta*keep;
}
// HDR BT.2020-domain shadow safety: strictly positive & monotonic even when
// base + rawDelta <= 0 or total > 1, preventing G/B channel collapse into
// negative BT.2020 and inter-layer shadow corrosion when stacking NR layers.
float shadowSafeHdr2020(float b, float rawD, float reqD) {
    if (reqD >= 0.0) return b + reqD;
    if (b <= 0.0) return b;
    const float anchorDelta = min(rawD, 0.0);
    const float anchor = b + anchorDelta;
    if (anchor > 1e-5 && reqD < anchorDelta)
        return anchor / (1.0 + (anchorDelta - reqD) / anchor);
    if (b + reqD <= 0.0)
        return b / (1.0 + (-reqD) / max(b, 1e-5));
    return b + reqD;
}
float hdrPerceptualGuide(float3 c) {
    const float y = max(dot(c, float3(0.212639, 0.715169, 0.072192)), 0.0);
    return pow(y / (y + 1.0), 0.25);
}
// Bilateral resampling of the change uses the preserved high-resolution base
// as the edge guide. It never interpolates the high-resolution base itself.
[numthreads(16,16,1)] void main(uint3 id:SV_DispatchThreadID){
    uint w,h,nw,nh;baseTex.GetDimensions(w,h);nrInput.GetDimensions(nw,nh);
    if(id.x>=w||id.y>=h)return;
    float4 base=baseTex[id.xy];
    const bool hdr = unused > 0.5;
    const int2 last = int2(nw, nh) - 1;
    [branch] if (residualStack > 0) {
        const float3 result = StackNrResidual(base.rgb, nrInput[id.xy].rgb, int2(id.xy), last, hdr);
        WriteNrOutput(id.xy, float4(result, base.a));
        return;
    }
    float protection=NrProtection(float2(id.xy)+0.5,uint2(w,h),protectionEnabled,featherPixels,regions);
    if(total==0||protection>=1){WriteNrOutput(id.xy,base);return;}
    float2 pos=(float2(id.xy)+0.5)*float2(nw,nh)/float2(w,h)-0.5;
    float3 delta=0;
    [branch] if(w==nw&&h==nh){
        // 1:1 native NR extent: the exact direct tap (2 loads instead of 8).
        delta=nrFinal[id.xy].rgb-nrInput[id.xy].rgb;
    }else{
        int2 origin=(int2)floor(pos);float2 f=frac(pos);float weights=0;
        const float baseGuide = hdr ? hdrPerceptualGuide(base.rgb) : 0.0;
        for(int y=0;y<2;++y)for(int x=0;x<2;++x){
            int2 q=clamp(origin+int2(x,y),int2(0,0),int2(nw-1,nh-1));
            float3 low=nrInput[q].rgb;
            float weight=(x?f.x:1-f.x)*(y?f.y:1-f.y);
            if (hdr) weight /= 1.0 + 48.0 * abs(baseGuide - hdrPerceptualGuide(low));
            else weight /= 1 + 16 * dot(abs(base.rgb-low),float3(0.2126,0.7152,0.0722));
            delta+=(nrFinal[q].rgb-low)*weight;weights+=weight;
        }
        delta/=max(weights,1e-6);
    }
    float3 rawDelta=delta;
    if(darken!=1||brighten!=1)delta=min(delta,0)*darken+max(delta,0)*brighten;
    if(color!=1||luminance!=1){
        float dy=dot(delta,float3(0.2126,0.7152,0.0722));float3 chroma=delta-dy;float gain=color;
        // PushFPS 4.2.1: above 100 % the colour change is carried on past what the enhancement made, and
        // where that change is already large twice of it leaves the picture's own colours (a user: "gets
        // easily distorted, kinda hard to find a good point"). So the part above 100 % tapers with the size
        // of the change, measured against the pixel's brightness: small changes are strengthened as asked,
        // and what is added never passes (color-1)*kPushColorKnee of that brightness. Up to 100 % this is
        // the statement it always was. The same rule is push_shape_ref::colorDelta (PushEnhanceShape.h),
        // which the graphics test compares this shader against: change both together.
        if(color>1){
            float level=max(dot(base.rgb,float3(0.2126,0.7152,0.0722)),0.02*(unused>0.5?203.0/80.0:1.0));
            float shift=max(abs(chroma.r),max(abs(chroma.g),abs(chroma.b)))/level;
            gain=1+(color-1)*0.25/(0.25+shift);
        }
        delta=dy*luminance+chroma*gain;
    }
    bool pushShape=pushShapeParams.w>0.5;
    uint pushZones=uint(pushShapeParams.x+0.5),pushMore=uint(pushShapeParams.y+0.5);
    if(pushShape)delta=PushShapeDelta(base.rgb,delta,pushZones,pushMore,unused>0.5);
    delta*=total*(1-protection);
    if(pushShape&&(pushMore>>8)!=0)delta=PushCapDelta(base.rgb,delta,pushMore,unused>0.5);
    float3 result;
    if (hdr) {
        if (all(delta == 0.0)) {
            result = base.rgb;
        } else {
            const float3 base2020 = HdrTo2020(base.rgb);
            const float3 raw2020 = HdrTo2020(rawDelta);
            const float3 req2020 = HdrTo2020(delta);
            const float3 safe2020 = max(float3(
                shadowSafeHdr2020(base2020.r, raw2020.r, req2020.r),
                shadowSafeHdr2020(base2020.g, raw2020.g, req2020.g),
                shadowSafeHdr2020(base2020.b, raw2020.b, req2020.b)), 0.0);
            result = base.rgb + HdrTo709(safe2020 - base2020);
        }
    } else {
        result=float3(shadowSafe(base.r,rawDelta.r,delta.r),
                      shadowSafe(base.g,rawDelta.g,delta.g),
                      shadowSafe(base.b,rawDelta.b,delta.b));
    }
    // Shape look before safety correction so artistic hue/tone/clarity edits are
    // not wiped out before they run, then enforce safety guardrails and EV stops.
    [branch] if (fineEnabled > 0.5) {
        const int2 center = clamp(int2(floor(pos + 0.5)), 0, last);
        const float preShapeDelta = dot(delta, kNrFineTuneLuma);
        result = NrShapeLook(base.rgb, result, hdr, center, last, preShapeDelta, total * luminance * (1 - protection), false);
    }
    if(correctionEnabled>0.5)
        result=NrApplyCorrection(base.rgb,result,hdr,hueProtection,chromaProtection,highlightProtection,localCompression,
            neutralProtection,colorRetention,luminanceRetention,shadowProtection);
    [branch] if (fineEnabled > 0.5) {
        result = NrLimitLook(base.rgb, result, hdr, fineMaxBrighten, fineMaxDarken, fineMaxChroma);
    }
    if (hdr) {
        const float3 r2020 = HdrTo2020(result);
        if (any(r2020 < 0.0)) result = HdrTo709(max(r2020, 0.0));
        WriteNrOutput(id.xy, float4(result, base.a));
    } else {
        WriteNrOutput(id.xy, float4(max(0, result), base.a));
    }
}
