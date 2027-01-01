# awk -f soma.awk syms.txt X_hh.txt X_hh.txt : soma por thread e funcao (o arquivo do perfil vai duas vezes: antes os mapas)
function hex(s, i,v){v=0;s=tolower(s);for(i=1;i<=length(s);i++)v=v*16+index("0123456789abcdef",substr(s,i,1))-1;return v}
FNR==1{nf++}
nf==1{k=++c[$1];A[$1,k]=$2;N[$1,k]=$3;next}
nf==2{if($1=="map"){split($2,r,"-");m++;lo[m]=hex(r[1]);hi[m]=hex(r[2]);of[m]=hex($4);fn[m]=$7;sub(/.*\//,"",fn[m])}next}
$1=="T"{if($4>200)tn[$2]=$4;next}
$1=="P"{if(!($2 in tn))next;a=hex($3);n=$4;t="";
 if(a>=3221225472)t="[kernel]";
 else if(a>=134217728&&a<136314880){g="D";o=a}
 else{for(i=1;i<=m;i++)if(a>=lo[i]&&a<hi[i])break; if(i>m)t="[codigo gerado]";else{g=(fn[i]=="libdsfast.so")?"L":(fn[i]~/libSDL2-2/)?"S":"";if(g=="")t=fn[i];else{b=0;for(j=i;j>0&&fn[j]==fn[i];j--)b=lo[j]-of[j]; o=a-(lo[i]-base(i))}}}
 if(t==""){x=1;y=c[g];while(x<y){z=int((x+y+1)/2);if(A[g,z]<=o)x=z;else y=z-1}t=(g=="L"?"*":g=="S"?"sdl:":"")N[g,x]}
 s[$2,t]+=n}
function base(i, j){for(j=i;j>1&&fn[j-1]==fn[i];j--);return 0+lo[i]-lo[j]}
END{for(k in s){split(k,q,SUBSEP);if(s[k]>=tn[q[1]]*0.01)printf "%s %d %5.1f%% %s\n",q[1],tn[q[1]],100*s[k]/tn[q[1]],q[2]}}
