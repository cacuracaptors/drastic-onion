# awk -f soma2.awk syms_L.txt syms.txt(D e S) X_hh.txt X_hh.txt : so o desenho do 3D (threads 9 + 6) e a parte da emulacao, por funcao
function hex(s, i,v){v=0;s=tolower(s);for(i=1;i<=length(s);i++)v=v*16+index("0123456789abcdef",substr(s,i,1))-1;return v}
FNR==1{nf++}
nf<=2{if(nf==2&&$1=="L")next;k=++c[$1];A[$1,k]=$2;N[$1,k]=$3;next}
nf==3{if($1=="map"){split($2,r,"-");m++;lo[m]=hex(r[1]);hi[m]=hex(r[2]);of[m]=hex($4);fn[m]=$7;sub(/.*\//,"",fn[m])}next}
$1=="P"{w=($2==9||$2==6)?"3D":$2==0?"emu":"";if(w=="")next;n=$4;tt[w]+=n;a=hex($3);g="";t="";
 if(a>=134217728&&a<136314880){g="D";o=a}
 else{for(i=1;i<=m;i++)if(a>=lo[i]&&a<hi[i])break;if(i<=m&&fn[i]=="libdsfast.so"){g="L";o=a-(lo[i]-base(i))}else t=a>=3221225472?"[kernel]":i>m?"[gerado]":fn[i]}
 if(g!=""){x=1;y=c[g];while(x<y){z=int((x+y+1)/2);if(A[g,z]<=o)x=z;else y=z-1}t=(g=="L"?"*":"")N[g,x]}
 s[w,t]+=n}
function base(i, j){for(j=i;j>1&&fn[j-1]==fn[i];j--);return 0+lo[i]-lo[j]}
END{for(k in s){split(k,q,SUBSEP);if(s[k]>=tt[q[1]]*0.015)printf "%s %d %.1f %s\n",q[1],tt[q[1]],100*s[k]/tt[q[1]],q[2]}}
