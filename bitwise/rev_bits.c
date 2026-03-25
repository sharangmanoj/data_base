#include <stdio.h>
void main()
{
    int i = 0xABCD;

    //1st output 0xCDAB
    i= ((i&0x00FF)<<8) | ((i&0xFF00)>>8);

    printf("0x%X\n",i);
    printf("\n");

    //2nd output 0xDCBA
    i= ((i&0xF000)>>4) | ((i&0x0F00)<<4) | ((i&0xF0)>>4) | ((i&0x0F)<<4);

    printf("0x%X\n",i);
    printf("\n");

    //3rd output 0xDBCA
    i= ((i&0xF000) | (i&0x0F00)>>4) | ((i&0x000F) | (i&0x00F0)<<4);

    printf("0x%X\n",i);
    printf("\n");

}