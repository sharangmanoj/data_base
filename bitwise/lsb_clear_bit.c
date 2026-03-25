#include <stdio.h>
void main()
{
    int n=256,c=0;
    while((n&1) == 0)
    {
        c++;
        n=n>>1;
    }
    printf("lsb_clear_bit -> %d\n",c);
}