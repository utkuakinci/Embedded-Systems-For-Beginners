/*
 * Project 1: a traffic light at a pedestrian crossing.
 *
 *   - Car lights:        red D8 (PA9), yellow D7 (PA8), green D6 (PB10)
 *   - Pedestrian lights: red D11 (PA7), green D12 (PA6)
 *   - "Wait" light:      LD2 (PA5), on while a crossing request is waiting
 *   - Buttons:           B1 (PC13) and an external button on D2 (PA10)
 *
 * The cars have green until a pedestrian presses a button. Then the light goes
 * through yellow and red, the pedestrians walk, their green blinks as a warning,
 * and the cars get green again. The cars always keep green for at least
 * MIN_GREEN_MS, even if someone keeps pressing.
 *
 * The program is a state machine: `state` says which phase is running, and
 * `state_started` when it began. The main loop only checks whether it is time
 * to move on. The button interrupt doesn't change the lights, it only sets a flag.
 *
 * Pins: UM1724, Table 19. Clocks: 16 MHz HSI.
 */

#include <stdint.h>

#define RCC_AHB1ENR     (*(volatile uint32_t *)0x40023830U)
#define RCC_APB2ENR     (*(volatile uint32_t *)0x40023844U)

#define GPIOA_MODER     (*(volatile uint32_t *)0x40020000U)
#define GPIOA_PUPDR     (*(volatile uint32_t *)0x4002000CU)
#define GPIOA_BSRR      (*(volatile uint32_t *)0x40020018U)
#define GPIOB_MODER     (*(volatile uint32_t *)0x40020400U)
#define GPIOB_BSRR      (*(volatile uint32_t *)0x40020418U)
#define GPIOC_MODER     (*(volatile uint32_t *)0x40020800U)

#define SYSCFG_EXTICR3  (*(volatile uint32_t *)0x40013810U)  /* lines 8-11 (RM0390, 8.2.5) */
#define SYSCFG_EXTICR4  (*(volatile uint32_t *)0x40013814U)  /* lines 12-15 (RM0390, 8.2.6) */

#define EXTI_IMR        (*(volatile uint32_t *)0x40013C00U)
#define EXTI_RTSR       (*(volatile uint32_t *)0x40013C08U)
#define EXTI_FTSR       (*(volatile uint32_t *)0x40013C0CU)
#define EXTI_PR         (*(volatile uint32_t *)0x40013C14U)

#define NVIC_ISER1      (*(volatile uint32_t *)0xE000E104U)
#define NVIC_IPR_BYTE(n) (*(volatile uint8_t *)(0xE000E400U + (n)))

#define SYST_CSR        (*(volatile uint32_t *)0xE000E010U)
#define SYST_RVR        (*(volatile uint32_t *)0xE000E014U)
#define SYST_CVR        (*(volatile uint32_t *)0xE000E018U)

/* Port A pins */
#define WALK_GREEN_PIN  6U                   /* D12 */
#define WALK_RED_PIN    7U                   /* D11 */
#define CAR_YELLOW_PIN  8U                   /* D7 */
#define CAR_RED_PIN     9U                   /* D8 */
#define BUTTON_PIN      10U                  /* D2, external button to GND */
#define LD2_PIN         5U                   /* on-board LED: "wait" */
/* Port B pin */
#define CAR_GREEN_PIN   10U                  /* D6 */
/* Port C pin */
#define B1_PIN          13U                  /* on-board button */

#define EXTI15_10_IRQn  40U

/* Durations in milliseconds. Shorten them while testing. */
#define MIN_GREEN_MS    8000U                /* cars keep green at least this long */
#define YELLOW_MS       3000U
#define ALL_RED_MS      1000U                /* everyone has red: the crossing clears */
#define WALK_MS         6000U
#define WALK_BLINK_MS   4000U                /* the pedestrian green blinks: hurry up */
#define BLINK_HALF_MS   250U                 /* 2 blinks per second */

typedef enum
{
    CARS_GREEN = 0,
    CARS_YELLOW,
    ALL_RED_BEFORE_WALK,
    WALK,
    WALK_BLINK,
    ALL_RED_AFTER_WALK
} state_t;

/* Watch these in the debugger */
volatile uint32_t ms_ticks;                  /* milliseconds since reset, counted by SysTick */
volatile uint32_t crossing_requested;        /* set by the button interrupt */
volatile uint32_t presses;                   /* every edge the interrupt saw, bounces included */
volatile state_t state;
static uint32_t state_started;               /* ms_ticks when the current state began */

void SysTick_Handler(void)
{
    ms_ticks++;
}

/* Both buttons share this handler: lines 10 to 15 have one vector together */
void EXTI15_10_IRQHandler(void)
{
    uint32_t pending = EXTI_PR & ((1U << BUTTON_PIN) | (1U << B1_PIN));

    EXTI_PR = pending;                       /* clear by writing 1 */
    if (pending != 0U)
    {
        /* Setting a flag twice is harmless, so contact bounce doesn't matter here */
        crossing_requested = 1U;
        presses++;
    }
}

static void pin_a(uint32_t pin, uint32_t on)
{
    GPIOA_BSRR = (on != 0U) ? (1U << pin) : (1U << (pin + 16U));
}

static void set_car_lights(uint32_t red, uint32_t yellow, uint32_t green)
{
    pin_a(CAR_RED_PIN, red);
    pin_a(CAR_YELLOW_PIN, yellow);
    GPIOB_BSRR = (green != 0U) ? (1U << CAR_GREEN_PIN) : (1U << (CAR_GREEN_PIN + 16U));
}

static void set_walk_lights(uint32_t red, uint32_t green)
{
    pin_a(WALK_RED_PIN, red);
    pin_a(WALK_GREEN_PIN, green);
}

/* Switches the lights for a new state and remembers when it began */
static void enter_state(state_t next)
{
    state = next;
    state_started = ms_ticks;

    switch (next)
    {
    case CARS_GREEN:
        set_car_lights(0U, 0U, 1U);
        set_walk_lights(1U, 0U);
        break;
    case CARS_YELLOW:
        set_car_lights(0U, 1U, 0U);
        set_walk_lights(1U, 0U);
        break;
    case ALL_RED_BEFORE_WALK:
    case ALL_RED_AFTER_WALK:
        set_car_lights(1U, 0U, 0U);
        set_walk_lights(1U, 0U);
        break;
    case WALK:
        crossing_requested = 0U;             /* served: a new press now waits for the next cycle */
        set_car_lights(1U, 0U, 0U);
        set_walk_lights(0U, 1U);
        break;
    case WALK_BLINK:
        set_car_lights(1U, 0U, 0U);
        set_walk_lights(0U, 1U);             /* the blinking itself happens in update() */
        break;
    default:
        break;
    }
}

/* Called over and over by the main loop: decides whether the current state is over */
static void update(void)
{
    uint32_t elapsed = ms_ticks - state_started;   /* correct even when ms_ticks wraps around */

    switch (state)
    {
    case CARS_GREEN:
        if ((crossing_requested != 0U) && (elapsed >= MIN_GREEN_MS))
        {
            enter_state(CARS_YELLOW);
        }
        break;
    case CARS_YELLOW:
        if (elapsed >= YELLOW_MS)
        {
            enter_state(ALL_RED_BEFORE_WALK);
        }
        break;
    case ALL_RED_BEFORE_WALK:
        if (elapsed >= ALL_RED_MS)
        {
            enter_state(WALK);
        }
        break;
    case WALK:
        if (elapsed >= WALK_MS)
        {
            enter_state(WALK_BLINK);
        }
        break;
    case WALK_BLINK:
        if (elapsed >= WALK_BLINK_MS)
        {
            enter_state(ALL_RED_AFTER_WALK);
        }
        else
        {
            /* on during even half-periods, off during odd ones */
            set_walk_lights(0U, ((elapsed / BLINK_HALF_MS) % 2U) == 0U);
        }
        break;
    case ALL_RED_AFTER_WALK:
        if (elapsed >= ALL_RED_MS)
        {
            enter_state(CARS_GREEN);
        }
        break;
    default:
        enter_state(ALL_RED_AFTER_WALK);     /* unknown state: the safe choice is red for everyone */
        break;
    }

    pin_a(LD2_PIN, crossing_requested);      /* the "wait" light */
}

static void hardware_init(void)
{
    RCC_AHB1ENR |= (1U << 0) | (1U << 1) | (1U << 2);   /* GPIOAEN, GPIOBEN, GPIOCEN */
    RCC_APB2ENR |= (1U << 14);                          /* SYSCFGEN */

    /* LEDs: outputs, all off first */
    GPIOA_BSRR = (1U << (WALK_GREEN_PIN + 16U)) | (1U << (WALK_RED_PIN + 16U)) |
                 (1U << (CAR_YELLOW_PIN + 16U)) | (1U << (CAR_RED_PIN + 16U)) |
                 (1U << (LD2_PIN + 16U));
    GPIOB_BSRR = (1U << (CAR_GREEN_PIN + 16U));

    GPIOA_MODER &= ~((3U << (WALK_GREEN_PIN * 2U)) | (3U << (WALK_RED_PIN * 2U)) |
                     (3U << (CAR_YELLOW_PIN * 2U)) | (3U << (CAR_RED_PIN * 2U)) |
                     (3U << (LD2_PIN * 2U)));
    GPIOA_MODER |=  (1U << (WALK_GREEN_PIN * 2U)) | (1U << (WALK_RED_PIN * 2U)) |
                    (1U << (CAR_YELLOW_PIN * 2U)) | (1U << (CAR_RED_PIN * 2U)) |
                    (1U << (LD2_PIN * 2U));
    GPIOB_MODER &= ~(3U << (CAR_GREEN_PIN * 2U));
    GPIOB_MODER |=  (1U << (CAR_GREEN_PIN * 2U));

    /* Buttons: inputs. The external one needs the internal pull-up, B1 has one on the board. */
    GPIOA_MODER &= ~(3U << (BUTTON_PIN * 2U));
    GPIOA_PUPDR &= ~(3U << (BUTTON_PIN * 2U));
    GPIOA_PUPDR |=  (1U << (BUTTON_PIN * 2U));
    GPIOC_MODER &= ~(3U << (B1_PIN * 2U));

    /* EXTI line 10 <- port A (0000), line 13 <- port C (0010) */
    SYSCFG_EXTICR3 &= ~(0xFU << 8);
    SYSCFG_EXTICR4 &= ~(0xFU << 4);
    SYSCFG_EXTICR4 |=  (0x2U << 4);

    /* Falling edge: a press pulls the pin from high to low */
    EXTI_RTSR &= ~((1U << BUTTON_PIN) | (1U << B1_PIN));
    EXTI_FTSR |=  (1U << BUTTON_PIN) | (1U << B1_PIN);
    EXTI_PR    =  (1U << BUTTON_PIN) | (1U << B1_PIN);
    EXTI_IMR  |=  (1U << BUTTON_PIN) | (1U << B1_PIN);

    NVIC_IPR_BYTE(EXTI15_10_IRQn) = (uint8_t)(5U << 4);
    NVIC_ISER1 = (1U << (EXTI15_10_IRQn - 32U));

    /* SysTick: interrupt every 1 ms (PM0214, 4.5.1: CLKSOURCE, TICKINT, ENABLE) */
    SYST_RVR = 16000U - 1U;
    SYST_CVR = 0U;
    SYST_CSR = (1U << 2) | (1U << 1) | (1U << 0);
}

int main(void)
{
    hardware_init();
    enter_state(ALL_RED_AFTER_WALK);         /* start safe: red for everyone, then green for cars */

    while (1)
    {
        update();
    }
}
