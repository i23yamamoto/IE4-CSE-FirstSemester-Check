//CSE Group:B Program
//This program is for correcting code.
#include "libs.h"       /* 前のmy3664hの内容は，libs/libs.hへ統合した */

volatile int tma_flag=FALSE;
volatile int sec_flag=FALSE;
volatile int tmv_flag=FALSE;
volatile int sec=0;
volatile unsigned long mode3_count = 0;
volatile unsigned long mode3_fin = 0;
volatile unsigned long timer_count = 0;

volatile int status = 0;          // MODE3用
volatile int mode4_status = 0;    // MODE4用
int key_shift=0;

/* 時計用変数 */
int clock_h = 0; /* 時 */
int clock_m = 0; /* 分 */
int clock_s = 0; /* 秒 */

/* アラーム用変数 */
int alarm_h = 7, alarm_m = 0; /* アラーム時刻 */
int alarm_on = FALSE;          /* アラーム有効フラグ */
int alarm_ringing = FALSE;     /* 鳴動中フラグ */

volatile int tempo_flag=FALSE;
int tempo_compare=0;
int tempo1_compare = 0;

//MODE5:ストップウォッチ
volatile unsigned long stopwatch_ms = 0;
volatile int stopwatch_run = FALSE;

//MODE6:サイコロ
volatile int dice_num = 1;
volatile int dice_run = FALSE;
void dice_display(int num);

unsigned long seed;
unsigned int rand_time;

int player = 1;
int cpu = 0;

char *hand[]={"","GU","CH","PA"};

#include <stdlib.h> 
#define PLAY_ING  1
#define PLAY_WAIT 2
#define PLAY_END  0

#define DEBUG          /* デバッグ中は，定義しておく */

static unsigned int matrix_led_pattern[8]=
  //{0x007e,0x0011,0x0011,0x0011,0x007e,0x7f00,0x4900,0x4900};
{0x7e7e,0x1111,0x1111,0x0011,0x007e,0x7f00,0x4900,0x4900};


const unsigned int dice_pattern[6][8] = {

{
//1
0x0000,
0x0000,
0x0000,
0x0018,
0x0018,
0x0000,
0x0000,
0x0000
},

{
//2
0x0000,
0x6000,
0x6000,
0x0000,
0x0000,
0x0600,
0x0600,
0x0000
},

{
//3
0x0000,
0x6000,
0x6000,
0x1800,
0x1800,
0x0600,
0x0600,
0x0000
},

{
//4
0x0000,
0x6600,
0x6600,
0x0000,
0x0000,
0x6600,
0x6600,
0x0000
},

{
//5
0x0000,
0x6600,
0x6600,
0x1800,
0x1800,
0x6600,
0x6600,
0x0000
},

{
//6
0x0000,
0xdb00,
0xdb00,
0x0000,
0x0000,
0xdb00,
0xdb00,
0x0000
}

};
/*列0～7のデータ(詳細は，過去のリストを読め)*/

/* int_timera() や int_imterv() の割込ルーチン(ボトムハーフの処理) */

#pragma interrupt                   /*割込処理ルーチンであることの指定*/
void int_timera(void){              
        volatile static int count=0;
	BIT_CLR(IRR1,6);      /* 本来のタイマA割り込みフラグクリア */
	tma_flag = TRUE;
	//	EI();         /* 必要に応じて EI()を実行  */
	/*32回呼び出されたら，if文の中が実行されて，sec_flagが有効になる*/
	if(++count >= 32){
	      count=0;
	      sec_flag = TRUE;
	      sec++;               /* secは，1秒ごとにインクリメントされる*/
        /*ここから追加*/
  /* 時計カウントアップ */
  clock_s++;
  if(clock_s >= 60){ clock_s=0; clock_m++; }
  if(clock_m >= 60){ clock_m=0; clock_h++; }
  if(clock_h >= 24){ clock_h=0; }
  /* アラーム鳴動チェック（どのモードでも動作） */
  if(alarm_on==TRUE && alarm_ringing==FALSE
  && clock_h==alarm_h && clock_m==alarm_m && clock_s==0){
    alarm_ringing=TRUE;
    snd_play("!C!E!G!^C !C!E!G!^C !C!E!G!^C");
  }
  /*ここまで追加*/
	}

#ifdef DEBUG
       { /*ボトムハーフ処理の余力チェック用コード*/
	 volatile long int loop;
	 for(loop=0;loop<1;loop++); 
       }

	if((IRR1 & 0x40)!=0){ /* 割り込みフラグの状態チェック */
	 ENABLE_LED_GREEN();  /* もし割り込みフラグが立ってたら緑色LED点灯 */
       }
#endif
}

#pragma interrupt
void int_timerv(void){         /* 約1[msec] ごとに呼び出されるようにする*/
       static unsigned int column=0;
       static int dice_cnt = 0;
       unsigned int i,p;
       /*スピーカ周りの値*/

       //卒業研究で作成してくれたコードから改変。
       //tempoを変更できるように改造 by T.nitta
       //下記のtempoやtempo_compareをconstでなく，変数にする。
       //但し，この計算をボトムハーフで毎回実行すると,処理が重いので
       //トップハーフで計算を行う。
       //       const int tempo=120;
       //       const int tempo_compare = 1000/(tempo * 16 / 60);
       //       const int tempo_compare = 3735 / tempo ;
       static int tempo_count=0;

       TCSRV &= ~0xe0;         /* タイマVの割り込みフラグクリア*/
       tmv_flag=TRUE;
       //1msごとにカウント
      if(stopwatch_run){
        stopwatch_ms++;
      }

      mode3_count++;
mode3_fin++;
timer_count++;

//サイコロ
if(dice_run)
{
    dice_cnt++;

    if(dice_cnt >= 50)
    {
        dice_cnt = 0;

        dice_num++;

        if(dice_num > 6)
        {
            dice_num = 1;
        }

        dice_display(dice_num);
    }
}
       /*int_timervは，割込禁止のまま,全力動作*/

       /* 1ms ごとにハードリアルタイムで動作させたい処理(matrix_led周り)*/

       column=(column+1) & 0x0007; /* column=(column++)&0x0007は，NGです…  */ 
       ENABLE_MATRIX_LATCH();      /*ラッチを有効にし，舞台裏でD-FFをセット */

       /*16bit (1列分) をシリアル転送*/
       for(p=matrix_led_pattern[column],i=0;i<16;i++,p<<=1){        
	 if((p&0x8000)==0){
	   DISABLE_MATRIX_SIN();
	 }else{
	   ENABLE_MATRIX_SIN();
	 }
	 SET_H_MATRIX_SCLK();SET_L_MATRIX_SCLK();   /* posエッジ一つ*/
       }

       ENABLE_MATRIX_BLANK();   /*以下の筒抜けと列変更は表示させない*/
       DISABLE_MATRIX_LATCH();  ENABLE_MATRIX_LATCH();  /*一瞬筒抜け*/
       SELECT_MATRIX_COLUMN(column);               /*j番目の列に変更*/
       DISABLE_MATRIX_BLANK();                          /*点灯させる*/


       /*スピーカ関連処理*/
       if(snd_check()==TRUE){
	 if(tempo_compare < ++tempo_count){
	   tempo_count = 0;
	   tempo_flag = TRUE;
	 }
       }


#ifdef DEBUG
       { /*ボトムハーフ処理の余力チェック用コード*/
	 volatile int loop;
	 for(loop=0;loop<10;loop++);
	 /*とある条件下での挙動(但し，その後にキー入力のコードを追加)*/
	 /*loop<461 :10分程度では,破綻を確認できず(但し，検証回数は1回だけ)*/
       }

       if((TCSRV & 0xe0)!=0){ /* 割り込みフラグの状態チェック */
	 ENABLE_LED_RED();    /* もし割り込みフラグが立ってたら赤色LED点灯*/
       }
#endif
}

/*タイマ関係の値設定*/
void timer_init(void){
	/*タイマAの設定(1/32[sec]ごとのタイマ割り込みを生成) */
	TMA = 0x9f; /* タイマA TCAとプリスケーラWのリセット(2011/12/15追加) */
	TMA = 0x9b; /* タイマA 1/32[sec]毎の割込の設定                      */
	/* 0x9b => 1001 1011 の内訳 (解説は，過去のリストを見よ)            */

	IENR1 |= 0x40; 	     /* タイマAの割り込み生成を有効にする*/

	/*タイマVの設定(マニュアルを見て,以下の3行の右辺を書き換えよ)*/
	TCORA = 124;    /*割り込み間隔が約1msになるようにする(125分周)*/
	TCRV0 = 0x4b;  /*コンペアマッチAで割り込み。その際にカウンタクリア*/
	TCRV1 = 0x01;  /*クロックは，内部のΦの128分周(16MHz/128)を用いる*/

	/*timervも必ず0からスタートさせる */
	TCNTV = 0x00;          /* タイマVの内部カウンタを0から開始*/
	BIT_CLR(IRR1,6);       /* タイマAの割り込みフラグクリア   */
	TCSRV &= ~0xe0;        /* タイマVの割り込みフラグクリア   */

	/* タイマWの設定(スピーカ用)*/
	TCRW = 0xbc;
}

/* main() などの割り込みルーチン以外の処理は，トップハーフの処理*/

/* User Interface のステートマシン (ここを作り込む)*/

/* 適切なモード名を入れることが望ましいが，MODE_0～とする。 */
/* 美しい書き方をするならば，適切なテーブルを持つ必要がある */
enum MENU_MODE{
  MODE_OUT_OF_MIN=-1,
  MODE_0,
  MODE_1,
  MODE_2,
  MODE_3,
  MODE_4,
  MODE_5,
  MODE_6,
  MODE_7,
  MODE_8,
  MODE_9,
  MODE_10,
  MODE_11,
  MODE_12,
  MODE_13,
  MODE_14,
  MODE_15,
  MODE_OUT_OF_MAX
};

//うぅ。下記のKとkの見分け(大文字小文字の見分け)が付かずに，
//１時間半の痛恨のロス(2011/12/19 00:37 by T.NITTA)
enum SW_CODE{
  KEY_NONE=0,         //キー入力無し 
  KEY_SHORT_U=(1<<4), //上短押し
  KEY_SHORT_D=(1<<3), //下短押し
  KEY_SHORT_L=(1<<2), //左短押し
  KEY_SHORT_R=(1<<1), //右短押し
  KEY_SHORT_C=(1<<0), //中央短押し
  KEY_LONG_U=(0x80 | (1<<4)), //上長押し
  KEY_LONG_D=(0x80 | (1<<3)), //下長押し
  KEY_LONG_L=(0x80 | (1<<2)), //左長押し
  KEY_LONG_R=(0x80 | (1<<1)), //右長押し
  KEY_LONG_C=(0x80 | (1<<0))  //中央長押し
};

typedef struct _UI_DATA{
  int mode;
  int prev_mode;
  unsigned char sw;
}UI_DATA;

extern void do_mode0(UI_DATA* ui_data);
extern void do_mode1(UI_DATA* ui_data);
extern void do_mode2(UI_DATA* ui_data);
extern void do_mode3(UI_DATA* ui_data);
extern void do_mode4(UI_DATA* ui_data);
extern void do_mode5(UI_DATA* ui_data);
extern void do_mode6(UI_DATA* ui_data);
extern void do_mode7(UI_DATA* ui_data);
extern void do_mode8(UI_DATA* ui_data);
extern void do_mode9(UI_DATA* ui_data);
extern void do_mode10(UI_DATA* ui_data);
extern void do_mode11(UI_DATA* ui_data);
extern void do_mode12(UI_DATA* ui_data);
extern void do_mode13(UI_DATA* ui_data);
extern void do_mode14(UI_DATA* ui_data);
extern void do_mode15(UI_DATA* ui_data);

UI_DATA* ui(char sw){ /* ミーリ型？ムーア型？どっちで実装？良く考えて */
  static UI_DATA ui_data={MODE_0,MODE_0,};
  int prev_mode;

  ui_data.sw=(sw & 0x9f); /*念のために，b6,b5を0にしておく*/
  prev_mode=ui_data.mode;

  switch(ui_data.mode){
  case MODE_0:
    do_mode0(&ui_data);
    break;
  case MODE_1:
    do_mode1(&ui_data);
    break;
  case MODE_2:
    do_mode2(&ui_data);
    break;
  case MODE_3:
    do_mode3(&ui_data);
    break;
  case MODE_4:
    do_mode4(&ui_data);
    break;
  case MODE_5:
    do_mode5(&ui_data);
    break;
  case MODE_6:
    do_mode6(&ui_data);
    break;
  case MODE_7:
    do_mode7(&ui_data);
    break;
  case MODE_8:
    do_mode8(&ui_data);
    break;
  case MODE_9:
    do_mode9(&ui_data);
    break;
  case MODE_10:
    do_mode10(&ui_data);
    break; 
  case MODE_11:
    do_mode11(&ui_data);
    break;
  case MODE_12:
    do_mode12(&ui_data);
    break; 
  case MODE_13:
    do_mode13(&ui_data);
    break;
  case MODE_14:
    do_mode14(&ui_data);
    break;
  case MODE_15:
    do_mode15(&ui_data);

  default:
    break;
 }

  ui_data.prev_mode=prev_mode;

  return &ui_data;
}

void do_mode0(UI_DATA* ud){
  static int matrix_scroll=FALSE;
  static int next_mode_data=MODE_0;
  int prev_next_mode_data;
  static char str[2];

  /*モード0で必ず実行するコードを記述*/
  prev_next_mode_data=next_mode_data;

  if(ud->prev_mode!=ud->mode){  /* 他のモードからモード0に遷移した時に実行 */
    /*必要なら，何らかのモードの初期化処理*/
    lcd_putstr(0,0,"MODE0->MODE0"); /*モード0の初期表示*/
    next_mode_data=MODE_0;
    prev_next_mode_data=MODE_0;
    matrix_scroll=FALSE;
  }

  switch(ud->sw){  /*モード内でのキー入力別操作*/

  case KEY_SHORT_U: /* 上短押し */
    if(next_mode_data  < (MODE_OUT_OF_MAX-1)){
      next_mode_data++;
    }
    break;

  case KEY_SHORT_D: /* 下短押し */
    if(next_mode_data  > (MODE_OUT_OF_MIN+1)){
      next_mode_data--;
    }
    break;

  case KEY_SHORT_L: /* 左短押し */
    FLIP_LED_RED(); //赤色LEDのフリップを実行
    break;

  case KEY_SHORT_R: /* 右短押し */
    FLIP_LED_GREEN();
    break;

  case KEY_LONG_L: /* 左長押し */
    FLIP_LED_BLUE();
    break;

  case KEY_LONG_R: /* 右長押し */
    if(matrix_scroll==FALSE){//マトリクスLEDのスクロールフラグのフリップ
      matrix_scroll=TRUE;
    }else{
      matrix_scroll=FALSE;
    }

    break;

  case KEY_LONG_C: /* 中央キーの長押し */
    ud->mode=next_mode_data;/*次は，モード変更*/
    break;

  default: /*上記以外*/
    break;
  }

  /* モードの終了時に処理するコード */
  if((prev_next_mode_data!=next_mode_data) || sec_flag==TRUE){ 
    /* 次の希望するモードの値が変わった時の処理 */
    if(next_mode_data < 10){
        str[0]='0'+next_mode_data;
        str[1]='\0';
        lcd_putstr(11,0,str);
    }else{
        lcd_putdec(11,0,2,next_mode_data);
    }
  }

  if(sec_flag==TRUE){ /* 1秒ごとの処理*/
    lcd_clear();
    lcd_putdec(0,1,5,sec);      /* LCDの下の行(1行目)に，経過秒数を表示 */
    lcd_putstr(0,0,"MODE0->MODE");
    if(next_mode_data < 10){
    lcd_putstr(11,0,str);
}else{
    lcd_putdec(11,0,2,next_mode_data);
}

    /*コメント：ここでは，LCDの再描画処理を1秒ごとに行っている。        */
    /*これは，万が一，予期せぬノイズで，LCDの表示に誤動作が発生しても， */
    /*1秒後には，回復させるという効果を期待している。ハードの世界では， */
    /*いくら工夫しても，防ぎようが無いノイズがあったりするのです…。    */
    /*不具合の発生確率は，「コストをある程度かければ」下げることが可能。*/

    /*ついでに，matrix_ledのスクロールも行ってみる*/
    if(matrix_scroll!=FALSE){ 
      /*FALSEでチェックしているのは，0でのチェックの方が一般に高速だから*/
      /*なお，下記の関数は，単なるデバッグアウトなので，実行をし続けたら*/
      /*フォントテーブルを抜け出してしまい，表示が変になります。*/
      matrix_font_debug_out_sample(matrix_led_pattern);
    }

    sec_flag=FALSE;
  }

}

void do_mode1(UI_DATA* ud){
  static int tempo=120;

  if(ud->prev_mode!=ud->mode){  /* 他のモード遷移した時に実行 */
    /*必要なら，何らかのモードの初期化処理*/
    lcd_clear();
    lcd_putstr(0,0,"MODE1"); /*モード1の初期表示*/
    lcd_putstr(0,1,"TEMPO=120"); /*モード1の初期表示*/
    tempo=120;
    tempo_compare = 3735 / tempo; /* 1000/(tempo * 16 / 60) を展開 */
  }

  /*モード1は，真中ボタンが押されたら，MODE0に戻るだけの単純な処理*/
  /*それに，beta2のバージョンでは，音楽再生機能の起動部分を追加*/
  /*但し，main関数内で，キーのデバッグ表示を行っている*/
  switch(ud->sw){  /*モード内でのキー入力別操作*/
  case KEY_LONG_C:  /* 中央キーの長押し */
    ud->mode=MODE_0; /* 次は，モード0に戻る */
    break;

  case KEY_SHORT_L: /* 左のキーが押されたら,演奏開始*/
    snd_play("CDEFEDC EFG^A_GFE C C C C !C!C!D!D!E!E!F!FEDC");
    break;

  case KEY_SHORT_R: /* 右のキーが押されたら,演奏終了*/
    snd_stop();
    break;

  case KEY_SHORT_U: /* テンポUP */
    tempo+=10;
    if(tempo>=240)
      tempo=240;
    tempo_compare = 3735 / tempo;
    lcd_putdec(6,1,3,tempo);
    break;

  case KEY_SHORT_D: /* テンポDOWN */
    tempo-=10;
    if(tempo<=60)
      tempo=60;
    tempo_compare = 3735 / tempo;
    lcd_putdec(6,1,3,tempo);
    break;
  }

}


/*時計表示のアルゴリズムの一部*/
void show_sec(void){
  char data[6];
  int h,s;
  int sec_hold=sec; /* 値を生成している最中に，secが変わると嫌なので，   */
                    /* ここで，secの値を捕まえる。secの値は，ボトムハーフ*/
                    /* で変化させているので，運が悪いと処理中に変化する。*/

  s=sec_hold % 60;
  h=(sec_hold / 60); /* ここで，hの値の健全性は，検証していないからね。*/
                     /* ヒントは，「secは，int型」*/

  data[0]='0'+h/10;
  data[1]='0'+h%10;
  data[2]=':';
  data[3]='0'+ s/10;
  data[4]='0'+ s%10;
  data[5]='\0';

  lcd_putstr(16-5,1,data);
}

void show_clock(void){
  char data[9];
  int h=clock_h, m=clock_m, s=clock_s;

  data[0]='0'+h/10; data[1]='0'+h%10;
  data[2]=':';
  data[3]='0'+m/10; data[4]='0'+m%10;
  data[5]=':';
  data[6]='0'+s/10; data[7]='0'+s%10;
  data[8]='\0';

  lcd_putstr(0,1,data); /* HH:MM:SS を下段に表示 */
}

//Converted by taya
void do_mode2(UI_DATA* ud){

  if(ud->prev_mode!=ud->mode || sec_flag==TRUE){
    if(ud->prev_mode != ud->mode){
      lcd_clear();
      lcd_putstr(0,0,"MODE2:CLOCK");
    }
    if(sec_flag == TRUE){
      show_clock();
      sec_flag = FALSE;
    }
  }

  switch(ud->sw){
  case KEY_LONG_C:
    ud->mode=MODE_0;
    break;
  case KEY_SHORT_R: /* 右短押しで時刻セットへ */
    ud->mode = MODE_9;
    break;
  }
}

//sako
void do_mode3(UI_DATA* ud){
  if(ud->prev_mode!=ud->mode){
    //key_shift = 0;
    //lcd_clear();
    //lcd_putstr(0,0,"MODE3 MUSIC");
    //lcd_putstr(0,1,"KEY=");
    //lcd_putdec(4,1,2,key_shift);
 
    //key_shift = 0;
 
    key_shift = 0;
 
    lcd_clear();
    lcd_putstr(0,0,"MODE3 MUSIC");
    lcd_putstr(0,1,"KEY=");
    
    if(key_shift == 0){
      lcd_putstr(4,1," 0");
    } else {
      lcd_putdec(4,1,2,key_shift);
    }
  }
  
  switch(ud->sw){
    case KEY_SHORT_U:
    if(key_shift < 12)
        key_shift++;
 
    lcd_putdec(4,1,2,key_shift);
    break;
 
case KEY_SHORT_D:
    if(key_shift > 0)
        key_shift--;
 
    if(key_shift == 0){
        lcd_putstr(4,1," 0");
    }
    else{
        lcd_putdec(4,1,2,key_shift);
    }
    break;
 
case KEY_SHORT_L:
 
    snd_play("CDEFEDC EFG^A_GFE C C C C !C!C!D!D!E!E!F!FEDC");
 
    break;
 
case KEY_SHORT_R:
 
    snd_stop();
 
    break;
 
case KEY_LONG_C:
 
    ud->mode=MODE_0;
 
    break;
  }
}

//fujimoto
void do_mode4(UI_DATA* ud){
  static int tempo1=120;
  key_shift=0;

  if(ud->prev_mode!=ud->mode){  /* 他のモード遷移した時に実行 */
    /*必要なら，何らかのモードの初期化処理*/
    lcd_clear();
    lcd_putstr(0,0,"MODE4"); /*モード1の初期表示*/
    lcd_putstr(0,1,"TEMPO=120"); /*モード1の初期表示*/
    tempo1=120;
    tempo_compare = 3735 / tempo1; /* 1000/(tempo * 16 / 60) を展開 */
    }
  

  /*モード1は，真中ボタンが押されたら，MODE0に戻るだけの単純な処理*/
  /*それに，beta2のバージョンでは，音楽再生機能の起動部分を追加*/
  /*但し，main関数内で，キーのデバッグ表示を行っている*/
  switch(ud->sw){  /*モード内でのキー入力別操作*/
  case KEY_LONG_C:  /* 中央キーの長押し */
    ud->mode=MODE_0; /* 次は，モード0に戻る */
    break;

  case KEY_SHORT_L: /* 左のキーが押されたら,演奏開始*/
    snd_play("CCGG^AA_G FFEEDDC GGFFEED GGFFEED CCGG^AA_G FFEEDDC");
    break;

  case KEY_SHORT_R: /* 右のキーが押されたら,演奏終了*/
    snd_stop();
    break;

  case KEY_SHORT_U: /* テンポUP */
    tempo1+=10;
    if(tempo1>=240)
      tempo1=240;
    tempo_compare = 3735 / tempo1;
    lcd_putdec(6,1,3,tempo1);
    break;

  case KEY_SHORT_D: /* テンポDOWN */
    tempo1-=10;
    if(tempo1<=60)
      tempo1=60;
    tempo_compare = 3735 / tempo1;
    lcd_putdec(6,1,3,tempo1);
    break;
    }
}
//nakamura
void do_mode5(UI_DATA* ud){
  static unsigned long prev_time=0;
    char buf[16];

    if(ud->prev_mode!=ud->mode){
        lcd_clear();

        lcd_putstr(0,0,"MODE5:STOPWATCH");
        stopwatch_ms=0;
        stopwatch_run=FALSE;
        prev_time=0;

        lcd_putstr(0,1,"00.000");
    }

    switch(ud->sw){

    case KEY_SHORT_C:     /*中央短押し*/
        stopwatch_run=!stopwatch_run;
        break;

    case KEY_SHORT_L:     /*左短押し*/
        if(stopwatch_run==FALSE){
            stopwatch_ms=0;
        }
        break;

    case KEY_LONG_C:      /*中央長押し*/
        stopwatch_run=FALSE;
        ud->mode=MODE_0;
        break;
    }

    if(prev_time!=stopwatch_ms){

        unsigned long ms;
        unsigned int sec;
        unsigned int msec;

        ms=stopwatch_ms;

        sec=ms/1000;
        msec=ms%1000;

        buf[0]='0'+(sec/10);
        buf[1]='0'+(sec%10);
        buf[2]='.';
        buf[3]='0'+(msec/100);
        buf[4]='0'+((msec/10)%10);
        buf[5]='0'+(msec%10);
        buf[6]='\0';

        lcd_putstr(0,1,"        ");
        lcd_putstr(0,1,buf);

        prev_time=stopwatch_ms;
    }
}
//nakamura
void do_mode6(UI_DATA* ud){
  static int old_num = 0;
    int i;

    if(ud->prev_mode != ud->mode)
    {
        lcd_clear();

        dice_num = 1;
        dice_run = TRUE;

        lcd_putstr(0,0,"MODE6:DICE");

        dice_display(1);
    }

    switch(ud->sw)
    {
    case KEY_SHORT_C:

        dice_run = !dice_run;

        if(!dice_run)
        {
            snd_play("C");
        }

        break;

case KEY_LONG_C:

    dice_run = FALSE;

    for(i=0;i<8;i++)
    {
        matrix_led_pattern[i] = 0x0000;
    }

    ud->mode = MODE_0;
    break;
    }

    if(old_num != dice_num)
    {
        lcd_putstr(0,1,"      ");
        lcd_putdec(0,1,1,dice_num);

        old_num = dice_num;
    }
}
//表示
void dice_display(int num)
{
    int i;

    for(i=0;i<8;i++)
    {
        matrix_led_pattern[i]
            = dice_pattern[num-1][i];
    }
}
//minoda
void do_mode7(UI_DATA* ud){
  static int sum = 0;
    static int play = PLAY_ING;
    static int prev_sum = -1;
    static int wait_count = 0;
    int r = 0;

    // 1. モード遷移時の初期化
    if (ud->prev_mode != ud->mode) {
        lcd_clear();
        lcd_putstr(0, 0, "MODE7:BlackJack");
        srand(TCNTV);
        sum = 0;
        play = PLAY_ING;
        prev_sum = -1;
        wait_count = 0;
    }

    // ★追加: どの状態でもLONG_Cでモード0へ遷移
    if (ud->sw == KEY_LONG_C) {
        ud->mode = MODE_0;
        return; // モード遷移時は以後の処理をスキップ
    }

    // 2. ゲームの状態に応じた分岐
    if (play == PLAY_ING) {
        // 表示更新（変更時のみ）
        if (sum != prev_sum) {
            lcd_putstr(0, 1, "NOW:    ");
            lcd_putdec(4, 1, 2, sum);
            prev_sum = sum;
        }

        switch(ud->sw) {
            case KEY_SHORT_R:
                r = (rand() % 10) + 1;
                sum = sum + r;
                break;
            case KEY_SHORT_L:
                lcd_clear();
                lcd_putstr(0, 1, "YOUR RECORD:");
                lcd_putdec(13, 1, 2, sum);
                wait_count = 0;
                play = PLAY_WAIT;
                break;
            // case KEY_LONG_C はここに不要なので削除
        }

        if (sum > 21) {
            lcd_clear();
            lcd_putstr(0, 1, "BURST!");
            wait_count = 0;
            play = PLAY_WAIT;
        }
    } 
    else if (play == PLAY_WAIT) {
        if (tmv_flag == TRUE) {
            wait_count++;
            tmv_flag = FALSE;
        }

        if (wait_count >= 1000) {
            play = PLAY_END;
        }
    }
}
//minoda
void do_mode8(UI_DATA* ud){
  static int count = 0; // 経過秒数用カウンタ
    static int ticount = 0;
    int remaining;        // 残り秒数

    // モード遷移した瞬間に初期化
    if (ud->prev_mode != ud->mode) {
        lcd_clear();
        lcd_putstr(0, 0, "MODE8:3minTimer");
        count = 0;
        ticount = 0;
    }

    // 1秒ごとの処理
    if (sec_flag == TRUE) {
        ticount++;
        if (ticount % 32 == 0 &&count < 180) {
            count++;
        }
        remaining = 180 - count;

    int m = remaining / 60;      // 分
    int s = remaining % 60;      // 秒

    // 表示用バッファ
    char buf[6];

    // 分の十の位(今回は0のみ)と一の位
    buf[0] = '0' + (m / 10); // 分の十の位（0固定）
    buf[1] = '0' + (m % 10); // 分の一の位
    buf[2] = ':';            // 区切り文字
    buf[3] = '0' + (s / 10); // 秒の十の位
    buf[4] = '0' + (s % 10); // 秒の一の位
    buf[5] = '\0';           // 終端文字

    // 指定した位置（例: 0行目から）に文字列として一括表示
    lcd_putstr(0, 1, buf);
        if (remaining == 0) {
            snd_play("CDEFEDC EFG^A_GFE C C C C !C!C!D!D!E!E!F!FEDC");
           
        }
    }

    // 中央ボタン長押しでMODE0に戻る
    switch(ud->sw) {
        case KEY_LONG_C:
            ud->mode = MODE_0;
            break;
    }
}

//taya 時刻設定
void do_mode9(UI_DATA* ud){
  static int editing=0; /* 0=時を編集, 1=分を編集, 2=秒を編集 */
  static int tmp_h, tmp_m, tmp_s;

  if(ud->prev_mode != ud->mode){ /* 初回遷移 */
    tmp_h = clock_h; tmp_m = clock_m; tmp_s = clock_s;
    editing = 0;
    lcd_clear();
    lcd_putstr(0,0,"SET TIME");
  }

  switch(ud->sw){
  case KEY_SHORT_U:
    if(editing==0){ tmp_h=(tmp_h+1)%24; }
    else if(editing==1){ tmp_m=(tmp_m+1)%60; }
    else { tmp_s=(tmp_s+1)%60; }
    break;
  case KEY_SHORT_D:
    if(editing==0){ tmp_h=(tmp_h+23)%24; } /* -1の代わりに+23 */
    else if(editing==1){ tmp_m=(tmp_m+59)%60; }
    else { tmp_s=(tmp_s+59)%60; }
    break;
  case KEY_SHORT_L: /* 左右で時/分/秒の切り替え */
  case KEY_SHORT_R:
    editing = (editing+1)%3;
    break;
  case KEY_LONG_C: /* 中央長押しで確定 */
    DI(); /* 割り込み禁止中に書き込む */
    clock_h=tmp_h; clock_m=tmp_m; clock_s=tmp_s;
    EI();
    ud->mode = MODE_2;
    break;
  }

  /* 下段にプレビュー表示（常時更新）*/
  {
    char buf[9];
    buf[0]='0'+tmp_h/10; buf[1]='0'+tmp_h%10;
    buf[2]=':'; buf[3]='0'+tmp_m/10; buf[4]='0'+tmp_m%10;
    buf[5]=':'; buf[6]='0'+tmp_s/10; buf[7]='0'+tmp_s%10;
    buf[8]='\0';
    lcd_putstr(0,1,buf);
    if(editing==0){ lcd_putstr(9,1,"<H"); }
    else if(editing==1){ lcd_putstr(9,1,"<M"); }
    else { lcd_putstr(9,1,"<S"); }
  }
}

//taya モグラ叩き
void do_mode10(UI_DATA* ud){
  static int score=0;
  static int time_left=30;
  static int mogura=0;
  static int hit_timer=0;
  static int game_over=FALSE;
  static char* hole_name[5]={"U","D","L","R","C"};
  static const unsigned char hole_key[5]={
    KEY_SHORT_U, KEY_SHORT_D,
    KEY_SHORT_L, KEY_SHORT_R, KEY_SHORT_C
  };

  if(ud->prev_mode != ud->mode){
    score=0; time_left=30; hit_timer=0; game_over=FALSE;
    mogura = sec % 5;
    lcd_clear();
    lcd_putstr(0,0,"MOGURA SC: 0");
  }

  if(game_over == TRUE){
    if(ud->sw == KEY_LONG_C){ ud->mode=MODE_0; }
    return;
  }

  if(sec_flag == TRUE){
    sec_flag = FALSE;
    time_left--;
    if(time_left <= 0){
      game_over = TRUE;
      snd_play("!C !C !G");
      lcd_clear();
      lcd_putstr(0,0,"GAME OVER!");
      lcd_putstr(0,1,"SCORE=");
      lcd_putdec(6,1,4,score);
      return;
    }
    hit_timer++;
    if(hit_timer >= 2){
      hit_timer = 0;
      mogura = (mogura + sec + 3) % 5;
    }
    lcd_putstr(0,0,"MOGURA SC:");
    lcd_putdec(10,0,3,score);
    lcd_putstr(0,1,"TM:");
    lcd_putdec(3,1,3,time_left);
    lcd_putstr(7,1,"[");
    lcd_putstr(8,1,hole_name[mogura]);
    lcd_putstr(9,1,"]");
  }

  if(ud->sw == KEY_LONG_C){
    snd_stop();
    ud->mode = MODE_0;
    return;
  }
  if(ud->sw != KEY_NONE){
    if(ud->sw == hole_key[mogura]){
      score++;
      hit_timer = 0;
      mogura = (mogura + sec + 1) % 5;
      snd_play("!C");
      lcd_putstr(0,0,"MOGURA SC:");
      lcd_putdec(10,0,3,score);
    }
  }
}

//taya カウントダウン
void do_mode11(UI_DATA* ud){
  static int set_m=3, set_s=0;
  static int rem_m=3, rem_s=0;
  static int running=FALSE;
  static int editing=0;        /* 0=分編集, 1=秒編集 */
  static int finished=FALSE;

  if(ud->prev_mode != ud->mode){
    running=FALSE; finished=FALSE; editing=0;
    rem_m=set_m; rem_s=set_s;
    lcd_clear();
    lcd_putstr(0,0,"TIMER");
  }

  switch(ud->sw){
  case KEY_LONG_C:
    snd_stop(); running=FALSE; finished=FALSE;
    ud->mode=MODE_0; return;

  case KEY_SHORT_C:
    if(finished==TRUE){
      finished=FALSE; snd_stop();
      rem_m=set_m; rem_s=set_s;
    } else {
      running = (running==FALSE) ? TRUE : FALSE;
    }
    break;

  case KEY_SHORT_L:
  case KEY_SHORT_R:
    if(running==FALSE && finished==FALSE){
      editing = 1 - editing;
    }
    break;

  case KEY_SHORT_U:
    if(running==FALSE && finished==FALSE){
      if(editing==0){ set_m=(set_m+1)%100; }
      else { set_s=(set_s+1)%60; }
      rem_m=set_m; rem_s=set_s;
    }
    break;

  case KEY_SHORT_D:
    if(running==FALSE && finished==FALSE){
      if(editing==0){ set_m=(set_m+99)%100; }
      else { set_s=(set_s+59)%60; }
      rem_m=set_m; rem_s=set_s;
    }
    break;
  }

  if(sec_flag==TRUE && running==TRUE){
    sec_flag=FALSE;
    if(rem_s > 0){
      rem_s--;
    } else if(rem_m > 0){
      rem_m--; rem_s=59;
    } else {
      running=FALSE; finished=TRUE;
      snd_play("!C!E!G !C!E!G !C!E!G^C");
    }
  } else if(sec_flag==TRUE){
    sec_flag=FALSE;
  }

  {
    char buf[9];
    lcd_putstr(0,0,"TIMER ");
    buf[0]='0'+rem_m/10; buf[1]='0'+rem_m%10;
    buf[2]=':'; buf[3]='0'+rem_s/10; buf[4]='0'+rem_s%10;
    buf[5]='\0';
    lcd_putstr(6,0,buf);
    if(finished==TRUE){
      lcd_putstr(0,1,"TIME UP! [C]RST");
    } else if(running==TRUE){
      lcd_putstr(0,1,"RUNNING [C]STOP ");
    } else {
      buf[0]='0'+set_m/10; buf[1]='0'+set_m%10;
      buf[2]=':'; buf[3]='0'+set_s/10; buf[4]='0'+set_s%10;
      buf[5]=' ';
      buf[6]='<'; buf[7]=(editing==0)?'M':'S'; buf[8]='\0';
      lcd_putstr(0,1,buf);
    }
  }
}

//taya アラーム
void do_mode12(UI_DATA* ud){
  static int editing=0; /* 0=時編集, 1=分編集 */

  if(ud->prev_mode != ud->mode){
    editing=0; alarm_ringing=FALSE;
    snd_stop();
    lcd_clear();
  }

  switch(ud->sw){
  case KEY_LONG_C:
    alarm_ringing=FALSE; snd_stop();
    ud->mode=MODE_0; return;

  case KEY_SHORT_C:
    if(alarm_ringing==TRUE){
      alarm_ringing=FALSE; alarm_on=FALSE; snd_stop();
    } else {
      alarm_on = (alarm_on==FALSE) ? TRUE : FALSE;
    }
    break;

  case KEY_SHORT_L:
  case KEY_SHORT_R:
    editing = 1 - editing;
    break;

  case KEY_SHORT_U:
    if(editing==0){ alarm_h=(alarm_h+1)%24; }
    else { alarm_m=(alarm_m+1)%60; }
    break;

  case KEY_SHORT_D:
    if(editing==0){ alarm_h=(alarm_h+23)%24; }
    else { alarm_m=(alarm_m+59)%60; }
    break;
  }

  if(sec_flag==TRUE){
    sec_flag=FALSE;
    if(alarm_on==TRUE && alarm_ringing==FALSE
      && clock_h==alarm_h && clock_m==alarm_m && clock_s==0){
      alarm_ringing=TRUE;
      snd_play("!C!E!G!^C !C!E!G!^C !C!E!G!^C");
    }
  }

  {
    char buf[9];
    char ind[3];
    lcd_putstr(0,0,"ALM ");
    buf[0]='0'+alarm_h/10; buf[1]='0'+alarm_h%10;
    buf[2]=':'; buf[3]='0'+alarm_m/10; buf[4]='0'+alarm_m%10;
    buf[5]=' ';
    if(alarm_ringing==TRUE){
      buf[6]='!'; buf[7]='!';
    } else if(alarm_on==TRUE){
      buf[6]='O'; buf[7]='N';
    } else {
      buf[6]='-'; buf[7]='-';
    }
    buf[8]='\0';
    lcd_putstr(0,0,buf);
    ind[0]='<';
    ind[1]=(editing==0)?'H':'M';
    ind[2]='\0';
    lcd_putstr(9,0,ind);
    show_clock(); /* 下段に現在時刻 */
  }
}

//taya 計算機
void do_mode13(UI_DATA* ud){
  static int phase=0;       /* 0=左辺入力 1=演算子選択 2=右辺入力 3=結果 */
  static int val_l=0;
  static int val_r=0;
  static int result=0;
  static int op=0;          /* 0=+ 1=- 2=* 3=/ */
  static int cur=4;         /* 編集中の桁（0=万,1=千,2=百,3=十,4=一）*/
  static int digits[5]={0,0,0,0,0};
  static int sign=1;        /* 1=正, -1=負 */
  static char op_char[4]={'+','-','*','/'};
  int i;

  #define DIGITS_TO_VAL(d,s) \
    ((s)*((d)[0]*10000+(d)[1]*1000+(d)[2]*100+(d)[3]*10+(d)[4]))

  #define INT_TO_STR6(n, b) { \
    int _n=(n), _neg=0; \
    if(_n<0){ _neg=1; _n=-_n; } \
    (b)[5]='0'+_n%10; _n/=10; \
    (b)[4]='0'+_n%10; _n/=10; \
    (b)[3]='0'+_n%10; _n/=10; \
    (b)[2]='0'+_n%10; _n/=10; \
    (b)[1]='0'+_n%10; \
    (b)[0]=_neg?'-':' '; \
  }

  /* 桁名ラベル（M=万,T=千,H=百,J=十,I=一）*/
  char cur_name[5][4];
  cur_name[0][0]='['; cur_name[0][1]='M'; cur_name[0][2]=']'; cur_name[0][3]='\0';
  cur_name[1][0]='['; cur_name[1][1]='T'; cur_name[1][2]=']'; cur_name[1][3]='\0';
  cur_name[2][0]='['; cur_name[2][1]='H'; cur_name[2][2]=']'; cur_name[2][3]='\0';
  cur_name[3][0]='['; cur_name[3][1]='J'; cur_name[3][2]=']'; cur_name[3][3]='\0';
  cur_name[4][0]='['; cur_name[4][1]='I'; cur_name[4][2]=']'; cur_name[4][3]='\0';

  if(ud->prev_mode != ud->mode){
    phase=0; op=0; cur=4; sign=1; val_l=0; val_r=0; result=0;
    for(i=0;i<5;i++) digits[i]=0;
    lcd_clear();
  }

  if(ud->sw == KEY_LONG_C){
    ud->mode=MODE_0; return;
  }

  if(phase==0 || phase==2){
    switch(ud->sw){
    case KEY_SHORT_U: digits[cur]=(digits[cur]+1)%10; break;
    case KEY_SHORT_D: digits[cur]=(digits[cur]+9)%10; break;
    case KEY_SHORT_L: if(cur>0) cur--; break;
    case KEY_SHORT_R: if(cur<4) cur++; break;
    case KEY_LONG_L:  sign=-sign; break;
    case KEY_SHORT_C:
      if(phase==0){
        val_l=DIGITS_TO_VAL(digits,sign);
        phase=1;
      } else {
        val_r=DIGITS_TO_VAL(digits,sign);
        if(op==0) result=val_l+val_r;
        else if(op==1) result=val_l-val_r;
        else if(op==2) result=val_l*val_r;
        else if(op==3 && val_r!=0) result=val_l/val_r;
        else result=0; /* ÷0ガード */
        phase=3;
      }
      for(i=0;i<5;i++) digits[i]=0;
      sign=1; cur=4;
      break;
    }
  } else if(phase==1){
    switch(ud->sw){
    case KEY_SHORT_U: op=(op+3)%4; break;
    case KEY_SHORT_D: op=(op+1)%4; break;
    case KEY_SHORT_C: phase=2; break;
    }
  } else { /* phase==3 */
    if(ud->sw==KEY_SHORT_C){
      phase=0; op=0; cur=4; sign=1; val_l=0; val_r=0;
      for(i=0;i<5;i++) digits[i]=0;
      lcd_clear();
    }
  }

  {
    char buf[17];
    for(i=0;i<16;i++) buf[i]=' ';
    buf[16]='\0';

    if(phase==0 || phase==2){
      int v=DIGITS_TO_VAL(digits,sign);
      lcd_putstr(0,0,"                ");
      buf[0]='C';buf[1]='A';buf[2]='L';buf[3]='C';buf[4]=' ';
      INT_TO_STR6(v, buf+5); buf[11]='\0';
      lcd_putstr(0,0,buf);
      lcd_putstr(0,1,"                ");
      lcd_putstr(0,1,cur_name[cur]);
      if(phase==2){
        char ob[3]; ob[0]=' '; ob[1]=op_char[op]; ob[2]='\0';
        lcd_putstr(4,1,ob);
      }
      buf[0]=(sign>0)?'+':'-'; buf[1]='\0';
      lcd_putstr(15,1,buf);
    } else if(phase==1){
      lcd_putstr(0,0,"                ");
      INT_TO_STR6(val_l, buf);
      buf[6]=' '; buf[7]=op_char[op]; buf[8]='\0';
      lcd_putstr(0,0,buf);
      lcd_putstr(0,1,"                ");
      lcd_putstr(0,1,"U/D:op  C:ok");
    } else {
      lcd_putstr(0,0,"                ");
      INT_TO_STR6(val_l, buf);
      buf[6]=op_char[op];
      INT_TO_STR6(val_r, buf+7); buf[13]='\0';
      lcd_putstr(0,0,buf);
      lcd_putstr(0,1,"                ");
      buf[0]='=';
      INT_TO_STR6(result, buf+1);
      buf[7]=' ';buf[8]='C';buf[9]='L';buf[10]='R';buf[11]='\0';
      lcd_putstr(0,1,buf);
    }
  }
}

unsigned long getrand(void){
    seed = (48271L * seed) & 0x7fffffff;
    return seed;
}
//yamamoto 早押し
void do_mode14(UI_DATA* ud){
    static int prev_status = -1; // 前回の状態を記憶しておく
 
    if (ud->prev_mode != ud->mode || status != prev_status) {
        lcd_clear();
        switch(status) {
            case 0:
                lcd_putstr(0, 0, "Start?");
                break;
            case 1:
                lcd_putstr(0, 0, "Ready...");
                break;
            case 3:
                lcd_putstr(0, 0, "It took");

                lcd_putdec(7, 0, 4, mode3_count);

                lcd_putstr(12, 0, "[ms]");

                break;

        }

        prev_status = status; // 状態を更新

    }
    if (ud->prev_mode != ud->mode) {
        status = 0;
        mode3_count = 0;
    }
    switch(ud->sw){
        case KEY_SHORT_C:
            if(status == 0){
                status = 1;
                seed = timer_count;
                rand_time = 1000 + (getrand() % 4001);
                mode3_count = 0;
            }
            else if(status == 2){
                status = 3;
            }
            break;
        case KEY_LONG_C:
            ud->mode = MODE_0;
            break;
    }


  if((status==1)&&(mode3_count > (rand_time))){
      status = 2;
      mode3_count=0;
      lcd_clear();
      lcd_putstr(0,0,"Push!!");
    }

  if((status==3)&&(mode3_fin==3000)){
        status = 0;
  }
}


//yamamoto じゃんけん
void do_mode15(UI_DATA* ud){
  if(ud->prev_mode!=ud->mode){
        mode4_status=0;
        seed=timer_count;
        lcd_clear();
    }

  switch(mode4_status){

    /*=========================
      手を選ぶ画面
    =========================*/
    case 0:

        lcd_putstr(0,0,"U:G R:C D:P");
        lcd_putstr(0,1,"YOU:");
        lcd_putstr(5,1,hand[player]);

        switch(ud->sw){

        case KEY_SHORT_U:
            player=1;
            break;

        case KEY_SHORT_R:
            player=2;
            break;

        case KEY_SHORT_D:
            player=3;
            break;

        case KEY_SHORT_C:

            cpu=(getrand()%3)+1;

            lcd_clear();
            lcd_putstr(0,0,"YOU:");
            lcd_putstr(5,0,hand[player]);

            lcd_putstr(9,0,"CPU:");
            lcd_putstr(14,0,hand[cpu]);

            if(player==cpu){
                lcd_putstr(0,1,"DRAW");
                ENABLE_LED_BLUE();
            }
            else if((player==1&&cpu==2)||
                    (player==2&&cpu==3)||
                    (player==3&&cpu==1)){
                lcd_putstr(0,1,"YOU WIN!");
                ENABLE_LED_GREEN();
            }
            else{
                lcd_putstr(0,1,"YOU LOSE");
                ENABLE_LED_RED();
            }

            mode4_status=1;
            break;

        case KEY_LONG_C:
            ud->mode=MODE_0;
            break;
        }

        break;

    /*=========================
      結果表示
    =========================*/
    case 1:

        switch(ud->sw){

        case KEY_SHORT_C:

            DISABLE_LED_RED();
            DISABLE_LED_GREEN();
            DISABLE_LED_BLUE();

            lcd_clear();

            mode4_status=0;

            break;

        case KEY_LONG_C:

            DISABLE_LED_RED();
            DISABLE_LED_GREEN();
            DISABLE_LED_BLUE();
            ud->mode=MODE_0;
            break;
        }

        break;
    }

}

int main(void){
         UI_DATA* ui_data=NULL;
	unsigned char sw=KEY_NONE;

	//	char test[]="hoge";

	DI();           /* 念のために速やかにDI() */ 
	io_init();      /* I/Oポートの初期化ルーチン(matrix,lcd周りも含む) */
	lcd_init();     /* LCDの初期化ルーチンを実行 */

	/*LCDの初期状態は，カーソルOFFで,ブリンクもOFFと仮にしておく*/
	lcd_cursor(OFF);
	lcd_blink(OFF); 

	/*スピーカ用のテンポ計算(とりあえずの初期値を設定)*/
	{
	  int tempo=120;
	  tempo_compare = 3735 / tempo; /* 1000/(tempo * 16 / 60) を展開 */
	}

	timer_init();   /* タイマの初期設定を実行(EIの直前に実行) */
  EI();	          /* 割り込みを許可  */

	//半角カタカナ一覧:LCDのカナ文字の記述は、半角カタカナで行う。
  //入力できないなら，ここからコピペすると良い。
	//ｱｲｳｴｵ ｶｷｸｹｺ ｻｼｽｾｿ ﾀﾁﾂﾃﾄ ﾅﾆﾇﾈﾉ ﾊﾋﾌﾍﾎ ﾏﾐﾑﾒﾓ ﾔﾕﾖ ﾗﾘﾙﾚﾛ  ﾜｦﾝ ﾞﾟ ｯ ｧｨｩｪｫ ｢｣
	
	//最初は，モード0から実行を想定。
	lcd_putstr(0,0,"MODE0->MODE0");

	for(;;){	  /* 組み込みシステムは，基本的には無限ループで実行 */


	  /* 以下のif文の中は，多分，1/32秒ごとに処理を行う*/
	  if(tma_flag == TRUE){ 
	    sw = sw_mng();       /* スイッチの入力チェック libs/key.c */
	    ui_data=ui(sw);           /* ユーザインタフェースの実行 */

	    if(ui_data->mode==MODE_1){
	      /* MODE1だったら，キー入力のデバッグアウトのデバッグ出力 */
	      key_debug_out_sample(); 
	    }

	    tma_flag=FALSE;
	  }

	  /* 以下の処理は，1msごとに行う */
	  if(tmv_flag==TRUE){

#if 0
	    /*スピーカのダイレクトコントロールは，beta2から*/
	    /*できないようになりました。*/
	    /*スピーカ用のポートは，タイマWというタイマから*/
	    /*タイマ出力を直接出力することになります*/
	    /*スピーカ用の関数 snd_mng(),snd_play(),snd_stop()などを*/
	    /*活用すること*/

	    /*とりあえず，モード1の時に，上のキーが短押しされたら，   */
	    /*(正確には，短押しの離された時に)，500Hzの音を短く出す   */
	    /*ようなスピーカのサンプルコード。                        */
	    /*スマートにスピーカを鳴らすのだったら，どこかで， フラグ */
	    /*が立ったら， FLIP_SPEAKER_DIRECT_CONTROL();を実行する   */
	    /*ようにするのだろうなぁ。きっと。多分。                  */
	    if(ui_data!=NULL && ui_data->mode==MODE_1 && sw==KEY_SHORT_U){
		FLIP_SPEAKER_DIRECT_CONTROL();
	    }
#endif
	    tmv_flag=FALSE;
	  }

	  if(tempo_flag){
	    snd_mng();
	    tempo_flag = FALSE;
	  }


	  SLEEP(); /*割込が入るまで，スリープさせる(消費電力低減!)*/
	}
	return 0;  /*この行は実行されないが、警告を出さないおまじない*/
}

/*************************************************************
 (1)  同様の指示で省略
 (2)  ~nitta/2021exp4/9_2014beta_sample/ の
     (以下も同様で省略)
 (3) 同様の指示で省略
 (4)～(9) 初回と同様。
 ************************************************************/

