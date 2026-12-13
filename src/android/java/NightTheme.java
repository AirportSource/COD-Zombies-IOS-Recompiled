package org.codex.codz.nativearm32;

import android.app.*;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.view.*;
import android.widget.*;
import java.io.*;

final class NightTheme {
    static final int PAPER=0xfff5f0e2,MUTED=0xffc7c3bb,EMBER=0xfffb7155,BLOOD=0xffa51e19,INK=0xff101112,TILE=0xef252524;
    static Typeface title,body;
    static void fonts(Context c){
        if(body!=null)return;
        title=Typeface.createFromAsset(c.getAssets(),"theme/title.ttf");
        body=Typeface.createFromAsset(c.getAssets(),"theme/body.ttf");
    }
    static int dp(Context c,int d){return Math.round(c.getResources().getDisplayMetrics().density*d);}
    static ColorStateList colors(){
        return new ColorStateList(new int[][]{{android.R.attr.state_checked},{android.R.attr.state_selected},{}},new int[]{EMBER,EMBER,MUTED});
    }
    static GradientDrawable tile(int c,int border){
        GradientDrawable d=new GradientDrawable();d.setColor(c);d.setStroke(2,border);return d;
    }
    static void button(Button b,boolean primary){
        Context c=b.getContext();fonts(c);
        b.setTypeface(body);b.setTextSize(16);b.setTextColor(PAPER);b.setAllCaps(false);
        b.setMinHeight(dp(c,43));b.setMinimumHeight(dp(c,43));b.setStateListAnimator(null);
        b.setPadding(dp(c,9),dp(c,5),dp(c,9),dp(c,5));
        b.setBackgroundTintList(null);
        StateListDrawable d=new StateListDrawable();
        d.addState(new int[]{-android.R.attr.state_enabled},tile(0xff3d3b39,0xff44413c));
        d.addState(new int[]{android.R.attr.state_pressed},tile(0xff821b12,EMBER));
        d.addState(new int[]{android.R.attr.state_selected},tile(BLOOD,0xffdc4f3d));
        d.addState(new int[]{android.R.attr.state_focused},tile(primary?BLOOD:TILE,PAPER));
        d.addState(new int[]{},tile(primary?BLOOD:TILE,primary?0xffbe3023:0xff484642));
        b.setBackground(d);
    }
    static void entry(EditText e){
        fonts(e.getContext());e.setTypeface(body);e.setTextColor(PAPER);e.setHintTextColor(MUTED);
        e.setBackgroundTintList(ColorStateList.valueOf(EMBER));e.setTextSize(17);
        e.setHighlightColor(0x99a51e19);e.setSingleLine(true);
    }
    static void spinner(Spinner v,String[] names){
        Context ctx=v.getContext();fonts(ctx);
        v.setPopupBackgroundDrawable(new ColorDrawable(INK));
        v.setBackgroundTintList(ColorStateList.valueOf(EMBER));
        v.setAdapter(new ArrayAdapter<String>(ctx,android.R.layout.simple_spinner_item,names){
            private TextView item(int i,boolean popup){
                TextView t=new TextView(ctx);
                t.setText(names[i]);t.setTypeface(body);t.setTextColor(PAPER);
                t.setTextSize(17);t.setSingleLine(true);t.setGravity(Gravity.CENTER_VERTICAL);
                int pad=dp(ctx,9);t.setPadding(pad,0,pad,0);t.setMinHeight(dp(ctx,popup?44:36));
                if(popup){
                    StateListDrawable d=new StateListDrawable();
                    d.addState(new int[]{android.R.attr.state_pressed},new ColorDrawable(BLOOD));
                    d.addState(new int[]{android.R.attr.state_selected},new ColorDrawable(BLOOD));
                    d.addState(new int[]{},new ColorDrawable(v.getSelectedItemPosition()==i?0xff55201a:TILE));
                    t.setBackground(d);
                }
                return t;
            }
            public View getView(int i,View unused,ViewGroup p){return item(i,false);}
            public View getDropDownView(int i,View unused,ViewGroup p){return item(i,true);}
        });
    }
    private static java.lang.ref.SoftReference<Bitmap> cached=new java.lang.ref.SoftReference<>(null);
    static final class Sky extends FrameLayout {
        final Bitmap art;
        final Paint paint=new Paint(Paint.FILTER_BITMAP_FLAG|Paint.ANTI_ALIAS_FLAG);
        final RectF rect=new RectF();
        LinearGradient shade;
        float offset,sw,side;
        Sky(Activity a){
            super(a);fonts(a);setWillNotDraw(false);setBackgroundColor(INK);
            Bitmap bg=cached.get();
            if(bg==null)try(InputStream in=a.getAssets().open("theme/airfield.png")){
                bg=BitmapFactory.decodeStream(in);cached=new java.lang.ref.SoftReference<>(bg);
            }catch(IOException ignored){}
            art=bg;
        }
        @Override protected void onMeasure(int ws,int hs){
            int w=MeasureSpec.getSize(ws),h=MeasureSpec.getSize(hs);
            int minWidth=Math.min(dp(getContext(),340),w-dp(getContext(),24));
            int formWidth=Math.max(minWidth,Math.min(dp(getContext(),600),Math.round(w*.53f)));
            side=Math.max(0,w-formWidth);
            if(getChildCount()>0){
                FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)getChildAt(0).getLayoutParams();
                lp.width=formWidth;lp.gravity=Gravity.RIGHT|Gravity.CENTER_VERTICAL;
            }
            super.onMeasure(ws,hs);
        }
        @Override protected void onSizeChanged(int w,int h,int oldW,int oldH){
            super.onSizeChanged(w,h,oldW,oldH);
            sw=Math.max(h*1.7778f,Math.min(w,side*2.08f));
            offset=Math.min(0,side*.5f-sw*.232f);
            shade=new LinearGradient(Math.max(0,side-w*.16f),0,side+w*.035f,0,0x00080a0b,0xcd080a0b,Shader.TileMode.CLAMP);
        }
        @Override protected void onDraw(Canvas c){
            super.onDraw(c);
            if(art==null)return;
            int w=getWidth(),h=getHeight();
            paint.setShader(null);paint.setColor(Color.WHITE);
            rect.set(offset,0,offset+sw,h);c.drawBitmap(art,null,rect,paint);
            paint.setColor(Color.BLACK);paint.setShader(shade);c.drawRect(0,0,w,h,paint);paint.setShader(null);
        }
    }
    static final class Tallies extends View {
        final Paint red=new Paint(Paint.ANTI_ALIAS_FLAG);
        Tallies(Context ctx){super(ctx);red.setColor(0xffc8281d);}
        protected void onDraw(Canvas c){
            float w=getWidth()/36f,h=getHeight()/32f;c.save();c.scale(w,h);
            for(int i=0;i<4;i++){red.setStrokeWidth(3.2f);c.drawLine(7+i*7,3+i%3,4+i*7,29-i%2,red);}
            red.setStrokeWidth(3);c.drawLine(1,26,34,6,red);c.restore();
        }
    }
    static View heading(Activity a,String label){
        fonts(a);
        LinearLayout row=new LinearLayout(a);row.setGravity(Gravity.CENTER_VERTICAL);
        row.setMinimumHeight(dp(a,44));int gap=dp(a,10);
        row.addView(new Tallies(a),new LinearLayout.LayoutParams(dp(a,28),dp(a,24)));
        TextView t=new TextView(a);t.setTypeface(title);t.setText(label.toUpperCase(java.util.Locale.ROOT));t.setTextColor(PAPER);
        t.setSingleLine(true);t.setAutoSizeTextTypeUniformWithConfiguration(13,25,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        t.setPadding(gap,0,0,0);row.addView(t,new LinearLayout.LayoutParams(0,dp(a,44),1));
        return row;
    }
    static void edgeToEdge(Window w){
        if(android.os.Build.VERSION.SDK_INT>=28){
            WindowManager.LayoutParams cfg=w.getAttributes();
            cfg.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            w.setAttributes(cfg);
        }
        w.getDecorView().setSystemUiVisibility(5894);
    }
    static Dialog dialog(Activity a,String title,View contents,String cancel,String submit,Runnable action){
        Dialog d=new Dialog(a,android.R.style.Theme_Material_Dialog_NoActionBar);
        Window win=d.getWindow();win.setBackgroundDrawable(new ColorDrawable(INK));
        edgeToEdge(win);
        Sky sky=new Sky(a);
        LinearLayout box=new LinearLayout(a);box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(dp(a,4),dp(a,6),dp(a,12),dp(a,8));
        sky.addView(box,new FrameLayout.LayoutParams(-1,-1));
        View header=heading(a,title);header.setPadding(dp(a,17),0,dp(a,16),0);box.addView(header);
        boolean field=contents instanceof EditText;
        if(field){
            entry((EditText)contents);box.setGravity(Gravity.CENTER_VERTICAL);
            LinearLayout.LayoutParams e=new LinearLayout.LayoutParams(-1,-2);e.setMargins(dp(a,16),0,dp(a,16),dp(a,6));
            box.addView(contents,e);
        }else box.addView(contents,new LinearLayout.LayoutParams(-1,0,1));
        if(cancel!=null){
            LinearLayout buttons=new LinearLayout(a);buttons.setGravity(Gravity.END|Gravity.CENTER_VERTICAL);
            buttons.setPadding(dp(a,16),dp(a,4),dp(a,16),0);box.addView(buttons);
            Button back=new Button(a);button(back,false);back.setText(cancel);back.setOnClickListener(v->d.dismiss());
            buttons.addView(back,new LinearLayout.LayoutParams(0,-2,1));
            if(submit!=null){
                Button ok=new Button(a);button(ok,true);ok.setText(submit);ok.setOnClickListener(v->{action.run();d.dismiss();});
                buttons.addView(ok,new LinearLayout.LayoutParams(0,-2,1));
            }
        }
        d.setContentView(sky);
        win.setLayout(-1,-1);
        return d;
    }
}