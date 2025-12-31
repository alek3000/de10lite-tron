#include <unistd.h>
#include <stdio.h>
#include <stdint.h>

/*******************************************************************************
 * This file provides address values that exist in the DE10-Lite Computer
 * This file also works for DE1-SoC, except change #define DE10LITE to 0
 ******************************************************************************/

#ifndef __SYSTEM_INFO__
#define __SYSTEM_INFO__

#define DE10LITE 0 // change to 0 for CPUlator or DE1-SoC, 1 for DE10-Lite

/* do not change anything after this line */

#if DE10LITE
 #define BOARD				"DE10-Lite"
 #define MAX_X		160
 #define MAX_Y		120
 #define YSHIFT		  8
#else
 #define MAX_X		320
 #define MAX_Y		240
 #define YSHIFT		  9
#endif


/* Memory */
#define SDRAM_BASE			0x00000000
#define SDRAM_END			0x03FFFFFF
#define FPGA_PIXEL_BUF_BASE		0x08000000
#define FPGA_PIXEL_BUF_END		0x0800FFFF
#define FPGA_CHAR_BASE			0x09000000
#define FPGA_CHAR_END			0x09001FFF

/* Devices */
#define LED_BASE			0xFF200000
#define LEDR_BASE			0xFF200000
#define HEX3_HEX0_BASE			0xFF200020
#define HEX5_HEX4_BASE			0xFF200030
#define SW_BASE				0xFF200040
#define KEY_BASE			0xFF200050
#define JP1_BASE			0xFF200060
#define ARDUINO_GPIO			0xFF200100
#define ARDUINO_RESET_N			0xFF200110
#define JTAG_UART_BASE			0xFF201000
#define TIMER_BASE			0xFF202000
#define TIMER_2_BASE			0xFF202020
#define MTIMER_BASE			0xFF202100
#define RGB_RESAMPLER_BASE    		0xFF203010
#define PIXEL_BUF_CTRL_BASE		0xFF203020
#define CHAR_BUF_CTRL_BASE		0xFF203030
#define ADC_BASE			0xFF204000
#define ACCELEROMETER_BASE		0xFF204020

/* Nios V memory-mapped registers */
#define MTIME_BASE             		0xFF202100

#endif

typedef uint16_t pixel_t;

//PROTOTYPES
void mtimer_ISR(void);
void setup_mtimecmp(void);
void setup_cpu_irqs(uint32_t new_mie_value);
void set_mtimer(volatile uint32_t *time_ptr, uint64_t new_time64);
uint64_t get_mtimer(volatile uint32_t *time_ptr);

void p1_init(void);
void p2_init(void);
void updateIn(void);
void updateBot(void);
void updatePos(void);
void checkDeath(void);
void createTrail(void);
void dispScore(void);
void drawBorder(void);
void drawPixel(int y, int x, pixel_t colour);
void rect(int y1, int y2, int x1, int x2, pixel_t c);
int delayVal(void);

volatile pixel_t *pVGA = (pixel_t *)FPGA_PIXEL_BUF_BASE;

const pixel_t blk = 0x0000;
const pixel_t wht = 0xffff;
const pixel_t red = 0xf800;
const pixel_t grn = 0x07e0;
const pixel_t blu = 0x001f;

void delay( int N )
{
	for( int i=0; i<N; i++ ) 
		*pVGA; // read volatile memory location to waste time
}





/* STARTER CODE BELOW. FEEL FREE TO DELETE IT AND START OVER */
static
 void handler(void) __attribute__ ((interrupt ("machine")));

typedef struct {
	int xpos;
	int ypos;
	int dx;
	int dy;
	int alive;
	int score;
	pixel_t hue;

} Player;

Player human;
Player bot;
int prev_key;
volatile int game_state;
int inq = 0;
int queuedx;
int queuedy;

void set_mtimer( volatile uint32_t *time_ptr, uint64_t new_time64 )
{
	*(time_ptr+0) = (uint32_t)0;
	// prevent hi from increasing before setting lo
	*(time_ptr+1) = (uint32_t)(new_time64>>32);
	// set hi part
	*(time_ptr+0) = (uint32_t)new_time64;
	// set lo part
}

uint64_t get_mtimer( volatile uint32_t *time_ptr)
{
	uint32_t mtime_h, mtime_l;
	// can only read 32b at a time
	// hi part may increment between reading hi and lo
	// if it increments, re-read lo and hi again
	do {
	mtime_h = *(time_ptr+1); // read mtime-hi
	mtime_l = *(time_ptr+0); // read mtime-lo
	} while( mtime_h != *(time_ptr+1) );
	// if mtime-hi has changed, repeat
	// return 64b result
	return ((uint64_t)mtime_h << 32) | mtime_l ;
}

volatile uint32_t *mtime_ptr = (uint32_t *) MTIMER_BASE;

void setup_mtimecmp()
{
	uint64_t mtime64 = get_mtimer( mtime_ptr );
	// read current mtime (counter)
	mtime64 = (mtime64/(uint64_t)delayVal() +1) * (uint64_t)delayVal();
	// compute end of next time PERIOD
	set_mtimer( mtime_ptr+2, mtime64 );
	// write first mtimecmp ("+2" == mtimecmp)
}

void setup_cpu_irqs( uint32_t new_mie_value )
{
	uint32_t mstatus_value, mtvec_value, old_mie_value;
	mstatus_value = 0b1000; // interrupt bit mask
	mtvec_value = (uint32_t) &handler; // set trap address

	__asm__ volatile( "csrc mstatus, %0" :: "r"(mstatus_value) );
	// master irq disable

	__asm__ volatile( "csrw mtvec, %0" :: "r"(mtvec_value) );
	// sets handler

	__asm__ volatile( "csrr %0, mie" : "=r"(old_mie_value) );
	__asm__ volatile( "csrc mie, %0" :: "r"(old_mie_value) );
	__asm__ volatile( "csrs mie, %0" :: "r"(new_mie_value) );
	// reads old irq mask, removes old irqs, sets new irq mask

	__asm__ volatile( "csrs mstatus, %0" :: "r"(mstatus_value) );
	// master irq enable
}

void setup_keys(void)
{
    volatile int *KEY_ptr = (int *)KEY_BASE;
    
    *(KEY_ptr + 3) = 0xF; 
    *(KEY_ptr + 2) = 0x3; 
}

void handler(void)
{
	int mcause_value;

	// inline assembly, links register %0 to mcause_value
	__asm__ volatile( "csrr %0, mcause" : "=r"(mcause_value) );
	
	if (mcause_value == 0x80000007) // machine timer
		mtimer_ISR();
	else if( mcause_value == 0x80000012){
		key_ISR();
	}
}







void updateIn(){
	volatile int * key_ptr = (int *)KEY_BASE;
	int key_read = *key_ptr;

	int newdxr = -human.dy;
	int newdyr = human.dx;

	int newdxl = human.dy;
	int newdyl = -human.dx;

	if( prev_key != 1 ){
		if( key_read == 1 ){
			human.dx = newdxr;
			human.dy = newdyr;
		}
		if( key_read>>1 == 1 ){
			human.dx = newdxl;
			human.dy = newdyl;
		}

		prev_key = 1;
	}
	else if(prev_key == 1){
		prev_key = 0;
	}

	return;
}

void p1_init(){
	human.xpos = MAX_X/3;
	human.ypos = MAX_Y/2;
	human.dx = -1;
	human.dy = 0;
	human.alive = 1;
	human.hue = blu;
}

void p2_init(){
	bot.xpos = 2*MAX_X/3;
	bot.ypos = MAX_Y/2;
	bot.dx = 1;
	bot.dy = 0;
	bot.alive = 1;
	bot.hue = red;
}

void updatePos(){
	human.xpos += human.dx;
	human.ypos += human.dy;

	bot.xpos += bot.dx;
	bot.ypos += bot.dy;

	return;
}

void updateBot(){
	volatile pixel_t looka = *(pVGA + ((bot.ypos+bot.dy)<<YSHIFT) + (bot.xpos + bot.dx ));
	volatile pixel_t lookb = *(pVGA + ((bot.ypos+2*bot.dy)<<YSHIFT) + (bot.xpos + 2*bot.dx ));

	int leftx = bot.dy;
	int lefty = -bot.dx;
	int rightx = -bot.dy;
	int righty = bot.dx;

	if( looka != blk || lookb != blk ){
		if( *(pVGA + ((bot.ypos+lefty)<<YSHIFT) + bot.xpos+leftx) == blk ){
			bot.dx = leftx;
			bot.dy = lefty;
		}
		else if( *(pVGA + ((bot.ypos+righty)<<YSHIFT) + bot.xpos+rightx) == blk ){
			bot.dx = rightx;
			bot.dy = righty;
		}
	}
	
	return;
}

void checkDeath(){
	if( *(pVGA + (human.ypos<<YSHIFT) + human.xpos) != blk && *(pVGA + (bot.ypos<<YSHIFT) + bot.xpos) != blk ){
		human.alive = 0;
		bot.alive = 0;
		return;
	}
	
	if( *(pVGA + (human.ypos<<YSHIFT) + human.xpos) != blk ){
		human.alive = 0;
		bot.score += 1;
	}

	if( *(pVGA + (bot.ypos<<YSHIFT) + bot.xpos) != blk ){
		bot.alive = 0;
		human.score += 1;
	}

	return;
}

void drawPixel( int y, int x, pixel_t colour )
{
	*(pVGA + (y<<YSHIFT) + x ) = colour;
}

pixel_t makePixel( uint8_t r8, uint8_t g8, uint8_t b8 )
{
	// inputs: 8b of each: red, green, blue
	const uint16_t r5 = (r8 & 0xf8)>>3; // keep 5b red
	const uint16_t g6 = (g8 & 0xfc)>>2; // keep 6b green
	const uint16_t b5 = (b8 & 0xf8)>>3; // keep 5b blue
	return (pixel_t)( (r5<<11) | (g6<<5) | b5 );
}

void drawBorder(){
	for( int i = 0; i < MAX_X; i++ ){
		drawPixel(0, i, wht);
		drawPixel(MAX_Y-1, i, wht);
	}
	for( int q = 0; q < MAX_Y; q++ ){
		drawPixel(q, 0, wht);
		drawPixel(q, MAX_X-1, wht);
	}

	return;
}

void createTrail(){
	drawPixel(human.ypos, human.xpos, human.hue);
	drawPixel(bot.ypos, bot.xpos, bot.hue);

	return;
}

void rect( int y1, int y2, int x1, int x2, pixel_t c )
{
	for( int y=y1; y<y2; y++ )
		for( int x=x1; x<x2; x++ )
			drawPixel( y, x, c );
}

int delayVal(){
	volatile int * sw_ptr = (int *)SW_BASE;
	int sw_read = *sw_ptr;


	if( sw_read == 1 ){
		return 500000000;
	}
	else if( sw_read == 2 ){
		return 10000000;
	}
	else if( sw_read == 4  ){
		return 2500000;
	}

	return 20000000;
}

void dispScore(){
	volatile int* disp1 = (int*)HEX3_HEX0_BASE;
	volatile int* disp2 = (int*)HEX5_HEX4_BASE;

	int lookUpTable[10] = {
		0x3F, // 0
		0x06, // 1
		0x5B, // 2
		0x4F, // 3
		0x66, // 4
		0x6D, // 5
		0x7D, // 6
		0x07, // 7
		0x7F, // 8
		0x6F  // 9
	};

	*disp1 = lookUpTable[bot.score];
	*disp2 = lookUpTable[human.score];
}

/*
void game( int state ){
	p1_init();
	p2_init();
	prev_key = 0;
	
	while( state == 1 ){
		dispScore();
		createTrail();
		
		updateIn();
		updateBot();
		updatePos();
		checkDeath();

		if( human.alive == 0 || bot.alive == 0 ){
			state = 0;
		}

		delay(delayVal());
	}

	return;
}*/
void key_ISR(void){
	volatile int * key_ptr = (int *)(KEY_BASE)+3;
	int key_read = *key_ptr;

	if( key_read == 1 && inq == 0){
		queuedx = -human.dy;
		queuedy = human.dx;
		inq = 1;
	}
	else if( key_read == 2 && inq == 0){
		queuedx = human.dy;
		queuedy = -human.dx;
		inq = 2;
	}
	else if( key_read == 1 && inq == 1 ){
		queuedx = human.dx;
		queuedy = human.dy;
		inq = 0;
	}
	else if( key_read == 2 && inq == 2 ){
		queuedx = human.dx;
		queuedy = human.dy;
		inq = 0;
	}

	*key_ptr = key_read;

	return;
}


void mtimer_ISR(void)
{
	uint64_t mtimecmp64 = get_mtimer( mtime_ptr+2 );
	// read mtimecmp

	mtimecmp64 += (uint64_t)delayVal();
	// time of future irq = one period in future

	set_mtimer( mtime_ptr+2, mtimecmp64 );
	// write next mtimecmp

	if( game_state == 1){
		dispScore();
		createTrail();
		
		human.dx = queuedx;
		human.dy = queuedy;

		updateBot();
		updatePos();
		inq = 0;
		checkDeath();

		if( human.alive == 0 || bot.alive == 0 ){
			game_state = 0;
		}
	}


}

int main(void)
{
	volatile int *LEDR_ptr = (int *) LEDR_BASE;
	setup_mtimecmp();
	setup_keys();
	setup_cpu_irqs( 0x40080 ); // enable mtimer IRQs
	game_state = 0;
	bot.score = 0;
	human.score = 0;
	
	while (1) {
		*LEDR_ptr = inq;

		if( game_state ==0 ){
			queuedx = -1;
			queuedy = 0;
			
			p1_init();
			p2_init();
			prev_key = 0;
			
			if( human.score != 9 && bot.score != 9 ){
				rect( 0, MAX_Y, 0, MAX_X, blk );
				drawBorder();
			}
			
			dispScore();
			if( human.score == 9 ){
				rect( 0, MAX_Y, 0, MAX_X, human.hue );
			}
			else if(  bot.score == 9){
				rect( 0, MAX_Y, 0, MAX_X, bot.hue );
			}

			game_state = 1;
		}
	}

	return;
}