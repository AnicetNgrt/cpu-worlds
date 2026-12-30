// An open-ocean cetacean. The body and flukes use the same metre,
// mechanical clock, local gravity and water level as their wake.
void swimmer(){
    const auto skin=Tissue::skin,fin=Tissue::fin,black=Tissue::nostril;
    const auto& g=a.genome;
    const D steel=lerp(h.deep,h.coat,.27);
    const D throat=lerp(h.soft,h.coat,.28);
    double breath=.5+.5*std::sin(.824*a.age+g.draw(214)*tau);
    double shape=g.draw(159);
    double thick=.986+.049*(shape-.5)+.013*breath;
    double mel=.068+.012*shape;
    double wave=std::sin(a.beat)*a.activity;
    D p={.284,.003,0.},shoulder={.122,.001,0.},hip={-.076,.002,0.};
    double girth=.106*thick;
    double hipRadius=.0884*thick;
    tendon(hip,shoulder,hipRadius,girth,h.coat,skin,y,1.,.876);
    tendon(shoulder,p,girth,mel,h.coat,skin,y,1.,.876);
    // The brow and melon blend smoothly into the jaw. The lower lip
    // stays joined at the hinge while the narrow rostrum opens.
    D melon={.315,.012,0.};
    D jaw={.317,-.025,0.};
    D beak={.438+.021*g.draw(145),-.028+.006*shape,0.};
    D tip=beak+x*.002-y*(.019+.004*breath);
    tendon(p,melon,mel,.054,h.coat,skin,y,.975,.902);
    tendon(jaw,beak,.038,.0147,steel,skin,y,.68,1.22);
    tendon({.272,-.041,0.},jaw-x*.011-y*.024,.049,.043,h.soft,skin,y,.65,1.06);
    tendon(jaw-y*.021,tip,.037,.011,throat,skin,y,.53,1.238);
    tendon(jaw-y*.014,beak-y*.011,.031,.013,h.pupil,black,y,.330,1.19);
    // A pinched blowhole on the top of the head and a pair of curved
    // lip margins. A longer breath is delayed until the body rises.
    const double arc=.0045*breath;
    const D direction=(p-shoulder).unit();
    const D above=y*direction.x-x*direction.y;
    const double taper=(mel-girth)/(p-shoulder).length();
    const double trim=1./std::sqrt(1.-taper*taper);
    auto radius=[&](double t){return (girth+t*taper)*trim;};
    D vent=shoulder+direction*.109+above*radius(.109);
    D tangent=direction+above*(taper*trim);
    oval(vent-y*.002,{.015,.004,.014},steel,skin,tangent);
    oval(vent+y*.0018,{.0021+arc,.0016,.0102},h.pupil,black,tangent);
    for(int s:{-1,1}){
        D out=z*double(s);
        double orbit=.142,lower=.024;
        D eye=shoulder+direction*orbit-above*lower+out*(.876*std::sqrt(std::pow(radius(orbit),2)-lower*lower));
        D gaze=(out+x*.159-y*.138).unit();
        D line=(x+y*.108).unit();
        // Cornea and ring lie nearly flush with the lateral eye band.
        oval(eye-out*.004,{.007,.014,.0086},steel,skin,gaze,line);
        oval(eye+gaze*.0009,{.004,.011,.0062},h.deep,black,gaze,line);
        oval(eye+gaze*.0037,{.0047,.0066,.0051},{.298,.228,.151},Tissue::iris,gaze,line);
        oval(eye+gaze*.0056,{.0037,.0049,.0038},{.043,.056,.071},Tissue::iris,gaze,line);
        D corner={.278,-.041,.051*s};
        D middle={.342,-.038,.037*s};
        D end=beak+out*.013-y*.01;
        tendon(corner,middle,.0028,.0023,h.pupil,black,y,.77,1.);
        tendon(middle,end,.0023,.0012,h.pupil,black,y,.79,1.);
        // The entire leading edge moves with the shoulder. The inner
        // folds and the tips trail the current steering impulse.
        D root={.146,-.052,.074*s};
        double drive=.036*std::sin(.783*a.beat-.33)*a.activity;
        D wrist=root+D{-.087,-.044+drive,.067*s};
        D toe=wrist+D{-.09,-.022+.43*drive,.031*s};
        D endtip=toe+D{-.033,.003+.2*drive,.002*s};
        D normal=(out*.491+y).unit();
        tendon(root,wrist,.031,.033,steel,fin,normal,.328,1.);
        tendon(wrist,toe,.033,.011,steel,fin,normal,.294,1.01);
        tendon(toe,endtip,.011,.001,h.deep,fin,normal,.361,1.);
    }

    // The median fin is a swept foil. Its leading edge folds into the
    // shoulder, and its concave trailing edge narrows toward the tip.
    D rudder={-.037,.086,0.};
    D neck={-.059,.133,0.};
    D edge={-.098,.167,0.};
    D top={-.132,.183+.009*g.swing(219),0.};
    tendon(rudder,neck,.073,.036,h.deep,fin,x,1.,.133);
    tendon(neck,edge,.036,.014,h.deep,fin,x,1.,.157);
    tendon(edge,top,.014,.0013,h.deep,fin,x,1.,.232);

    // Keep the contracting spinal joints inextensible. The stroke runs
    // from hip to peduncle with a phase lag. The skin uses coordinates on
    // that spine, without swimming through its own stripe each beat.
    D spine=hip;
    double previous=hipRadius,angle=0.;
    const double reach=.348;
    const int count=7;
    for(int k=0;k<count;k++){
        double u=k/double(count),v=(k+1)/double(count);
        double length=reach/count;
        double phase=a.beat-v*1.72;
        angle=(.166+.941*v)*a.activity*std::sin(phase)+.028*wave;
        D next=spine+D{-length*std::cos(angle),length*std::sin(angle),0.};
        double r=.026+(hipRadius-.026)*(1.-v)*(1.-.286*v)+.003*std::sin(v*.5*tau);
        double high=1.+.097*v;
        double narrow=.876-.245*v*v;
        Flex chart(angle,spine.x,spine.y,hip.x-reach*u,hip.y);
        tendon(spine,next,previous,r,h.coat,skin,y,high,narrow,chart);
        previous=r;
        spine=next;
    }
    // Both flukes meet the same peduncle. Passive bend at the outer
    // edge continues the stroke as the central chord changes direction.
    double pitch=.554*angle-.213*std::cos(a.beat-1.81)*a.activity;
    D chord=x*std::cos(pitch)-y*std::sin(pitch);
    D normal=y*std::cos(pitch)+x*std::sin(pitch);
    D fold=spine-chord*.021;
    tendon(spine+chord*.034,fold,.022,.023,steel,fin,normal,.529,1.);
    for(int s:{-1,1}){
        D out=z*double(s);
        double flow=std::cos(a.beat-2.193)*a.activity;
        D root=fold-chord*.006+out*.013;
        D mid=fold+out*.063+normal*(.008*flow)-chord*.026;
        D pin=fold+out*.113+normal*(.027*flow)-chord*.048;
        D tip=fold+out*.146+normal*(.048*flow)-chord*.092;
        tendon(root,mid,.037,.043,steel,fin,normal,.241,1.);
        tendon(mid,pin,.043,.023,steel,fin,normal,.197,1.);
        tendon(pin,tip,.023,.0012,steel,fin,normal,.194,1.);
    }
}
