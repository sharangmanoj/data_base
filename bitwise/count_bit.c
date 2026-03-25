#include<stdio.h>
#define COUNT_SET (num>>pos&1)
void main()
{
	int num,pos,c=0,clear=0;
	printf("Entre the num\n");
	scanf("%d",&num);

	for(pos=31;pos>=0;pos--)
	{
		if(COUNT_SET)
		c++;
		else
		clear++;
	}
	printf("count set bit %d\nCount clear bit=%d\n",c,clear);
	
}
