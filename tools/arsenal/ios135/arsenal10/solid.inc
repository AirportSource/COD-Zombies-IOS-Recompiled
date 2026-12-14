/* Solid cabinet and a rounded player footprint. Positive front points
 * away from its backing wall. Only move the local player, never a peer,
 * spectator, enemy, or the actor behind the wall on the next floor. */
static void mk_solid(u32 root,WalkPoint *p,ArSpot s){
    int dx=p->x-s.x,dz=p->z-s.z;
    int a=dx*s.nx+dz*s.nz,b=dz*s.nx-dx*s.nz;
    if(a < -134||a>=338||abs(b)>=354||abs(p->y-s.y)>310)return;
    const int front=168,half=184,r=170;
    int u=a>front?a-front:0,v=abs(b)>half?abs(b)-half:0;
    int d2=u*u+v*v;
    if(d2>=r*r)return;
    if(!d2){
        if(front-a<=half-abs(b))a=front+r;
        else b=b<0?-half-r:half+r;
    }else{
        float k=r/sqrtf((float)d2);
        if(u)a=front+(int)ceilf(k*u);
        if(v)b=(b<0?-1:1)*(half+(int)ceilf(k*v));
    }
    p->x=s.x+a*s.nx-b*s.nz;
    p->z=s.z+a*s.nz+b*s.nx;
    word(root+56)=(u32)p->x;
    word(root+64)=(u32)p->z;
}
