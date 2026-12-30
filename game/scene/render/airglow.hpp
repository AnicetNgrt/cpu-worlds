// Included inside Aurelia. The dim-light instrument transfers the upper
// H3+ and deep thermal bands into two visible channels. All source terms
// are evaluated at a physical parcel and undergo the camera-ray extinction.
// No color is chosen by camera height, zoom or projected brightness.
struct Noctilucent {
    inline static V emission(const AtmosphereSample& a,const LocalWind& w,
            const met::Tracer& sheet,V n,F h,F latitude,F night,F intercepted,
            F length,F opacity,F attenuation,F remain,bool gyres,bool physical=false){
        // Temperature in a compressed dry adiabat below the cold trap.
        // The transported thermodynamic anomaly perturbs the local
        // brightness temperature. The two-stream estimate is deliberately
        // confined to the resolved pressure range.
        F heat=sat(a.heat+.092f*sheet.spin+.113f*w.front);
        F kelvin=143.5f+541.f*hi(0,.122f-h)+29.2f*(heat-.43f);
        // 5 micrometre window, Wien limit, relative to a 267 K source.
        // sqrt(B(T)/B(267K)) since Aurelia stores display amplitudes.
        F x=hi(0.f,1438.7769f*(1.f/kelvin-1.f/267.f));
        F planck=sq(sq(transmit(.25f*x)));
        F ice=sat(.49f+.412f*a.cover+.29f*sheet.wet-.21f*heat);
        F column=hi(0,2.4f*a.front+1.92f*a.density+.42f*ice);
        F window=.129f+.871f/(1+column*(1+.271f*column));
        V thermal=V(.862f,.421f,.254f)*(0.2667600f*window*planck);

        // A broad thermospheric sheet tracks the magnetic oval. Waves
        // corrugate the pressure surface with the resolved shear and
        // transported eddies. Smooth finite support at the pressure top.
        F oval=bell((absF(latitude)-.86f)*18.4f);
        F ion=.647f+.318f*sat(.5f+.81f*w.belt+.37f*sheet.spin)+1.82f*oval;
        F z=h-.184f-.0052f*(sheet.spin+.71f*w.belt+.49f*w.front);
        F sheetShape=sq(sat(1.f-sq(z*48.f)));
        V upper=V(.243f,.633f,1.139f)*(ion*0.2042400f*sheetShape);
        // Downward diffuse field, attenuated from the upper sheet.
        // High and vertically thin ice receives more scattered light.
        F open=smooth(-.32f,.58f,a.cover-.52f*a.front+.38f*sheet.top);
        const F tide=gyres?smooth(.058f,.005f,h-.031f*sheet.top)*.68f:F(0);
        const F columnGlow=transmit(.92f*a.front)*(1.74f+.59f*sheet.top);
        open=mix(open,sat(.23f+1.23f*a.cover+.29f*ice)*columnGlow,tide);
        F escape=transmit((.183f-h)*3.42f+.79f*a.density);
        V veil=V(.311f,.687f,1.129f)*(ion*escape*(0.0263580f+0.1918200f*open));
        const F albedo=a.density/(.062f+a.density);
        veil=veil*mix(1.f,.53f+1.47f*albedo,tide);
        // Beer-integrated line source. The rapid branch avoids unstable
        // division on clear chords where the extinction rounds to zero.
        F effective=sel(opacity>.008f,intercepted/hi(opacity,.008f),
                        length*remain*(.5f+.5f*attenuation));
        // A wavelength-integrated thermal source scales with extinction.
        // Aurora emission is independent of it. Integrate the upper layer
        // in path length even where the neutral gas is almost transparent.
        if(physical)return ((thermal*thermal+veil*veil)*intercepted+
                            upper*upper*(effective*0.68f))*night;
        return ((thermal+veil)*intercepted+upper*effective)*(night*1.0000000f);
    }
};
