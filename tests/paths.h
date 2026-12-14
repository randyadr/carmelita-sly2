/* Same path helpers as launcher. */
static unsigned length(const W*s){unsigned n=0;while(s[n])n++;return n;}
static int append(W*d,unsigned cap,const W*s){unsigned a=length(d),b=length(s);if(a+b>=cap)return 0;for(unsigned i=0;i<=b;i++)d[a+i]=s[i];return 1;}
static int path(W*d,const W*s,const W*t){unsigned n=length(s);if(n && s[n-1]==L'\\' && *t==L'\\')++t;d[0]=0;return append(d,N,s)&&append(d,N,t);}
static void strip_trailing(W*s){unsigned n=length(s);while(n>3&&(s[n-1]==L'\\'||s[n-1]==L'/'))s[--n]=0;}
static int parent(W*d,const W*s){if(!path(d,s,L""))return 0;strip_trailing(d);unsigned n=length(d);while(n&&d[n-1]!=L'\\'&&d[n-1]!=L'/')--n;if(!n)return 0;d[n>3?n-1:n]=0;return 1;}
