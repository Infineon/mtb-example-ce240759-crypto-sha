/******************************************************************************
* File Name:   main.c
*
* Description: This is the source code for the MCU PDL Cryptography: SHA 
* Demonstration Example for ModusToolbox.
*
* Related Document: See README.md
*
*
*******************************************************************************
* (c) 2024-2026, Infineon Technologies AG, or an affiliate of Infineon
* Technologies AG. All rights reserved.
* This software, associated documentation and materials ("Software") is
* owned by Infineon Technologies AG or one of its affiliates ("Infineon")
* and is protected by and subject to worldwide patent protection, worldwide
* copyright laws, and international treaty provisions. Therefore, you may use
* this Software only as provided in the license agreement accompanying the
* software package from which you obtained this Software. If no license
* agreement applies, then any use, reproduction, modification, translation, or
* compilation of this Software is prohibited without the express written
* permission of Infineon.
*
* Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE
* IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
* INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF
* THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A
* SPECIFIC USE/PURPOSE OR MERCHANTABILITY.
* Infineon reserves the right to make changes to the Software without notice.
* You are responsible for properly designing, programming, and testing the
* functionality and safety of your intended application of the Software, as
* well as complying with any legal requirements related to its use. Infineon
* does not guarantee that the Software will be free from intrusion, data theft
* or loss, or other breaches ("Security Breaches"), and Infineon shall have
* no liability arising out of any Security Breaches. Unless otherwise
* explicitly approved by Infineon, the Software may not be used in any
* application where a failure of the Product or any consequences of the use
* thereof can reasonably be expected to result in personal injury.
*******************************************************************************/


/******************************************************************************
* Include header files
******************************************************************************/
#include "cy_pdl.h"
#include "cybsp.h"
#include "cy_retarget_io.h"
#include <string.h>
#include "mtb_hal.h"

/*******************************************************************************
* Macros 
********************************************************************************/
/* The input message size (inclusive of the string terminating character '\0').
 * Edit this macro to suit your message size */
#define MAX_MESSAGE_SIZE                    (100u)

/* Size of the message digest for SHA-256 encryption */
#define MESSAGE_DIGEST_SIZE                 (32u)

#define ASCII_RETURN_CARRIAGE               (0x0D)

#define UART_TIMEOUT_MS                     (1u)

#define SCREEN_HEADER "\r\n__________________________________________________"\
                  "____________________________\r\n*\t\tCE240759 PDL "\
                  "Cryptography: SHA Demonstration\r\n*\r\n*\tThis code example"\
                  "shows how to generate a 32-byte hash value for an\r\n*\t"\
                  "arbitrary user input message using the SHA2 algorithm"\
                  "in MCU\r\n*\tUART Terminal Settings: Baud Rate - "\
                  "115200 bps, 8N1\r\n*"\
                  "\r\n__________________________________________________"\
                  "____________________________\r\n"

#define SCREEN_HEADER1 "\r\n\n__________________________________________________"\
                  "____________________________\r\n"

/* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen */
#define CLEAR_SCREEN         "\x1b[2J\x1b[;H"

/* Number of bytes per line to be printed on the UART terminal */
#define BYTES_PER_LINE                        (16u)

/*******************************************************************************
* Data type definitions
********************************************************************************/
/* Data type definition to track the state machine accepting the user message */
typedef enum
{
    MESSAGE_ENTER_NEW,
    MESSAGE_READY,
    MESSAGE_NOT_READY
} message_status_t;

/*******************************************************************************
* Function Prototypes
********************************************************************************/
void print_msg_digest(uint8_t* data, uint8_t len);

/*******************************************************************************
* Global Variables
********************************************************************************/
/* UART object used for reading character from terminal */

cy_stc_crypto_sha_state_t sha_state;

/* Variables to hold the user message and the corresponding message digest */
CY_ALIGN(4) uint8_t message[MAX_MESSAGE_SIZE];
CY_ALIGN(4) uint8_t hash[MESSAGE_DIGEST_SIZE];

/* For the Retarget -IO (Debug UART) usage */
static cy_stc_scb_uart_context_t    UART_context;           /** UART context */
static mtb_hal_uart_t               UART_hal_obj;           /** Debug UART HAL object  */

/*******************************************************************************
* Function Name: main
********************************************************************************
* Summary:
* This is the main function for CM7 CPU. It's shows how to generate a 32-byte 
* hash value or message digest for an arbitrary user input message with the 
* SHA-2 algorithm using the Cryptographic hardware block in the MCU.
*
* Parameters:
*  void
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result = CY_RSLT_SUCCESS;
    
    cy_en_crypto_status_t crypto_status = CY_CRYPTO_NOT_INITIALIZED;

    /* Variable to track the status of the message entered by the user. */
    message_status_t msg_status = MESSAGE_ENTER_NEW;

    uint8_t msg_size = 0;

    bool uart_status = false;

    /* Initialize the device and board peripherals. */
    result = cybsp_init();

     /* Board init failed. Stop program execution. */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* Enable global interrupts */
    __enable_irq();
    
    /* Debug UART init */
    result = (cy_rslt_t)Cy_SCB_UART_Init(UART_HW, &UART_config, &UART_context);

    /* UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    Cy_SCB_UART_Enable(UART_HW);

    /* Setup the HAL UART */
    result = mtb_hal_uart_setup(&UART_hal_obj, &UART_hal_config, &UART_context, NULL);

    /* HAL UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    result = cy_retarget_io_init(&UART_hal_obj);

    /* HAL retarget_io init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }
    
    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen. */
    printf(CLEAR_SCREEN);

    printf(SCREEN_HEADER);

    /* Enable the Crypto block. */
    Cy_Crypto_Core_Enable(CRYPTO);

#if defined (CY_DEVICE_TVIIBH8M)
    SCB_DisableDCache();
#endif

    for (;;)
    {
        switch (msg_status)
        {
            case MESSAGE_ENTER_NEW:

                memset(message, 0, MAX_MESSAGE_SIZE);
                msg_size = 0;
                printf("\r\nEnter the message:\r\n");
                
                message[msg_size] = Cy_SCB_UART_Get(UART_HW);
                
                msg_status = MESSAGE_NOT_READY;
                break;

            case MESSAGE_NOT_READY:
                
                uart_status = Cy_SCB_UART_GetReceiveStatus(UART_HW, NULL);
                
                if ((uart_status) && (message[msg_size] != 0xff))
                {
                    /* Check if the ENTER Key is pressed. If pressed,
                     * set the message status as MESSAGE_READY.
                     */
                    if (message[msg_size] == '\r')
                    {
                        message[msg_size]='\0';
                        msg_status = MESSAGE_READY;
                    }
                    else
                    {
                        Cy_SCB_UART_Put(UART_HW, message[msg_size]);
                        
                        msg_size++;
                        /* Check if size of the message  exceeds MAX_MESSAGE_SIZE
                         * (inclusive of the string terminating character '\0')
                         */
                        if (msg_size > (MAX_MESSAGE_SIZE - 1))
                        {
                            printf("\r\n\nMessage length exceeds 100 characters!!!"
                                   " Please enter a shorter message\r\nor edit the macro"
                                   " MAX_MESSAGE_SIZE to suit your message size\r\n");
                            msg_status = MESSAGE_ENTER_NEW;
                            break;
                        }
                    }
                }
                
                message[msg_size] = Cy_SCB_UART_Get(UART_HW);
                
                break;

            case MESSAGE_READY:            
                /* Perform the message digest generation using SHA-256
                 * algorithm.
                 */
                crypto_status = Cy_Crypto_Core_Sha(CRYPTO, message, msg_size,
                                                   hash, CY_CRYPTO_MODE_SHA256);

                if(crypto_status == CY_CRYPTO_SUCCESS)
                {
                    printf("\r\n\nHash Value for the message:\r\n\n");
                    print_msg_digest(hash, MESSAGE_DIGEST_SIZE);
                }

                msg_status = MESSAGE_ENTER_NEW;
                break;
        }
    }
}

/*******************************************************************************
* Function Name: print_msg_digest()
********************************************************************************
* Summary: Function used to display the data in hexadecimal format
*
* Parameters:
*  uint8_t* data - Pointer to location of data to be printed
*  uint8_t  len  - length of data to be printed
*
* Return:
*  void
*
*******************************************************************************/
void print_msg_digest(uint8_t* data, uint8_t len)
{
    char print[10];
    for (uint32 i=0; i < len; i++)
    {
        if ((i % BYTES_PER_LINE) == 0)
        {
            printf("\r\n");
        }
        sprintf(print,"0x%02X ", *(data+i));
        printf("%s", print);
    }
    printf("\r\n");
    printf(SCREEN_HEADER1);
}

/* [] END OF FILE */
