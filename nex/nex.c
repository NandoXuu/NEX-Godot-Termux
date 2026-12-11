/*
 * NEX 0.2 - interpretador portavel em C11
 * Build: clang -std=c11 -O2 -Wall -Wextra nex.c -o nex
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <regex.h>

typedef enum { T_EOF, T_ID, T_NUM, T_STR, T_SYM } TK;
typedef struct { TK k; char *s; double n; int line; } Token;
typedef struct { Token *v; int n, cap, p; } Tokens;

static char *dup_n(const char *s, size_t n) { char *r=malloc(n+1); if(!r) exit(2); memcpy(r,s,n); r[n]=0; return r; }
#define strdup(s) dup_n((s), strlen(s))
static void push(Tokens *t, Token x) { if(t->n==t->cap){t->cap=t->cap? t->cap*2:128; t->v=realloc(t->v,sizeof(Token)*t->cap); if(!t->v)exit(2);} t->v[t->n++]=x; }
static int isid0(int c){ return isalpha(c)||c=='_'||(unsigned char)c>=128; }
static int isid(int c){ return isalnum(c)||c=='_'||(unsigned char)c>=128; }

static Tokens lex(const char *src) {
    Tokens t={0}; int i=0,line=1, angle_depth=0;
    while(src[i]) {
        if(src[i]=='\n'){line++; i++; continue;}
        if(isspace((unsigned char)src[i])){i++;continue;}
        if(src[i]=='-' && src[i+1]=='-'){while(src[i]&&src[i]!='\n')i++;continue;}
        if(isid0((unsigned char)src[i])) { int a=i++; while(isid((unsigned char)src[i]))i++; push(&t,(Token){T_ID,dup_n(src+a,i-a),0,line}); continue; }
        if(isdigit((unsigned char)src[i])) { char *e; double n=strtod(src+i,&e); int a=i; i=(int)(e-src); push(&t,(Token){T_NUM,dup_n(src+a,i-a),n,line}); continue; }
        if(src[i]=='"') { int a=++i; char *b=malloc(strlen(src+a)+1); int z=0; while(src[i]&&src[i]!='"'){ if(src[i]=='\\'&&src[i+1]){i++; char c=src[i++]; b[z++]=c=='n'?'\n':c=='t'?'\t':c;} else b[z++]=src[i++]; } if(src[i]=='"')i++; b[z]=0; push(&t,(Token){T_STR,b,0,line}); continue; }
        char three[4]={src[i],src[i+1],src[i+2],0};
        if(!strcmp(three,"<<:")||!strcmp(three,">>:")){push(&t,(Token){T_SYM,dup_n(three,3),0,line});i+=3;continue;}
        char two[3]={src[i],src[i+1],0};
        if(!strcmp(two,"<<")||(!strcmp(two,">>")&&angle_depth==0)||!strcmp(two,"!=")||!strcmp(two,"<=")||!strcmp(two,">=")||!strcmp(two,"==")){push(&t,(Token){T_SYM,dup_n(two,2),0,line});i+=2;continue;}
        if(src[i]=='<') angle_depth++;
        else if(src[i]=='>' && angle_depth>0) angle_depth--;
        push(&t,(Token){T_SYM,dup_n(src+i,1),0,line}); i++;
    }
    push(&t,(Token){T_EOF,"<eof>",0,line}); return t;
}

typedef enum { V_NIL,V_NUM,V_STR,V_BOOL,V_LIST,V_FUNC } VT;
typedef struct Expr Expr; typedef struct Stmt Stmt;
typedef struct Pair { char *key; struct Val *unused; } Pair;
typedef struct Val Val;
typedef struct { char **keys; Val *items; int n,cap; } List;
typedef struct { char **params; int n; Stmt *body; } Func;
struct Val { VT t; double num; char *str; int boolean; List *list; Func *fn; };

static Val nilv(void){return (Val){.t=V_NIL};}
static Val numv(double x){return (Val){.t=V_NUM,.num=x};}
static Val boolv(int x){return (Val){.t=V_BOOL,.boolean=!!x};}
static Val strv(const char *s){return (Val){.t=V_STR,.str=strdup(s?s:"")};}
static Val listv(void){Val v={.t=V_LIST};v.list=calloc(1,sizeof(List));return v;}
static Val copyv(Val v){ if(v.t==V_STR)return strv(v.str); return v; }

typedef struct Var { char *name; Val value; struct Var *next; } Var;
typedef struct Env { Var *vars; struct Env *parent; } Env;
static Val *getvar(Env *e,const char *name){for(;e;e=e->parent)for(Var*v=e->vars;v;v=v->next)if(!strcmp(v->name,name))return &v->value;return NULL;}
static void setvar(Env *e,const char *name,Val x){Val *p=getvar(e,name);if(p){*p=copyv(x);return;}Var*v=calloc(1,sizeof(Var));v->name=strdup(name);v->value=copyv(x);v->next=e->vars;e->vars=v;}

typedef enum { E_VAL,E_VAR,E_BIN,E_CALL,E_LIST,E_INDEX } ET;
struct Expr { ET t; char *op,*name; Val val; Expr *a,*b; Expr **args; char **keys; int n; };
typedef enum { S_EXPR,S_ASSIGN,S_FUNC,S_IF,S_WHILE,S_FOR,S_STOP,S_RETURN } ST;
struct Stmt { ST t; char *name; Expr *e,*e2; char **params; int np; Stmt *body,*alt,*next; };
typedef struct { Tokens *t; int failed; } Parser;
static Token *cur(Parser*p){return &p->t->v[p->t->p];}
static int eq(Parser*p,const char*s){return !strcmp(cur(p)->s,s);}
static Token take(Parser*p){return p->t->v[p->t->p++];}
static int accept(Parser*p,const char*s){if(eq(p,s)){take(p);return 1;}return 0;}
static void error(Parser*p,const char*m){if(!p->failed)fprintf(stderr,"NEX:%d: %s (perto de '%s')\n",cur(p)->line,m,cur(p)->s);p->failed=1;}
static int expect(Parser*p,const char*s){if(accept(p,s))return 1;error(p,"token inesperado; esperado outro simbolo");return 0;}
static Expr *ex(ET t){Expr*x=calloc(1,sizeof(Expr));x->t=t;return x;}
static Stmt *st(ST t){Stmt*x=calloc(1,sizeof(Stmt));x->t=t;return x;}
static int prec(const char*s){if(!strcmp(s,":")||!strcmp(s,"!=")||!strcmp(s,"==")||!strcmp(s,"<<")||!strcmp(s,">>")||!strcmp(s,"<<:")||!strcmp(s,">>:")||!strcmp(s,"<=")||!strcmp(s,">="))return 1;if(!strcmp(s,"+")||!strcmp(s,"-"))return 2;if(!strcmp(s,"*")||!strcmp(s,"/")||!strcmp(s,"%"))return 3;return 0;}
static Expr *parse_expr(Parser*p,int minp);
static Expr *primary(Parser*p){
    Token z=take(p); Expr*x=NULL;
    if(z.k==T_NUM){x=ex(E_VAL);x->val=numv(z.n);return x;}
    if(z.k==T_STR){x=ex(E_VAL);x->val=strv(z.s);return x;}
    if(z.k==T_ID){
        if(!strcmp(z.s,"True")||!strcmp(z.s,"true")){x=ex(E_VAL);x->val=boolv(1);return x;}
        if(!strcmp(z.s,"False")||!strcmp(z.s,"false")){x=ex(E_VAL);x->val=boolv(0);return x;}
        if(!strcmp(z.s,"no")||!strcmp(z.s,"nil")){x=ex(E_VAL);x->val=nilv();return x;}
        if(accept(p,"<")){x=ex(E_CALL);x->name=z.s;while(!eq(p,">")&&cur(p)->k!=T_EOF){x->args=realloc(x->args,sizeof(Expr*)*(x->n+1));x->args[x->n++]=parse_expr(p,1);if(!accept(p,","))break;}expect(p,">");return x;}
        x=ex(E_VAR);x->name=z.s;
        if(accept(p,"#")){x->t=E_INDEX;if(!eq(p,">")&&!eq(p,",")&&!eq(p,"]")&&!eq(p,"<"))x->a=parse_expr(p,4);if(accept(p,"<")){x->b=parse_expr(p,1);expect(p,">");}}
        return x;
    }
    if(!strcmp(z.s,"(")){x=parse_expr(p,1);expect(p,")");return x;}
    if(!strcmp(z.s,"<")){x=parse_expr(p,1);expect(p,">");return x;}
    if(!strcmp(z.s,"[")){x=ex(E_LIST);while(!eq(p,"]")&&cur(p)->k!=T_EOF){char*k=NULL;if(cur(p)->k==T_ID&&p->t->v[p->t->p+1].s&&!strcmp(p->t->v[p->t->p+1].s,":")){k=take(p).s;take(p);}x->args=realloc(x->args,sizeof(Expr*)*(x->n+1));x->keys=realloc(x->keys,sizeof(char*)*(x->n+1));x->keys[x->n]=k;x->args[x->n++]=parse_expr(p,1);if(!accept(p,","))break;}expect(p,"]");return x;}
    if(!strcmp(z.s,"-")){Expr*r=primary(p);Expr*zx=ex(E_BIN);zx->op=strdup("un-");zx->a=r;return zx;}
    error(p,"expressao invalida");return ex(E_VAL);
}
static Expr *parse_expr(Parser*p,int minp){Expr*l=primary(p);while(1){char op[8];snprintf(op,sizeof(op),"%s",cur(p)->s);int pr=prec(op);if(pr<minp||!pr)break;take(p);Expr*r=parse_expr(p,pr+1);Expr*n=ex(E_BIN);n->op=strdup(op);n->a=l;n->b=r;l=n;}return l;}
static Stmt *parse_block(Parser*p,const char*end1,const char*end2,const char*end3);
static Stmt *parse_one(Parser*p){
    if(accept(p,"func_")){Stmt*s=st(S_FUNC);if(cur(p)->k!=T_ID){error(p,"nome de funcao esperado");return s;}s->name=take(p).s;expect(p,"<");while(!eq(p,">")&&cur(p)->k!=T_EOF){s->params=realloc(s->params,sizeof(char*)*(s->np+1));s->params[s->np++]=take(p).s;if(!accept(p,","))break;}expect(p,">");s->body=parse_block(p,"end",NULL,NULL);accept(p,"end");return s;}
    if(accept(p,"if")){Stmt*s=st(S_IF);s->e=parse_expr(p,1);expect(p,"{");s->body=parse_block(p,"}",NULL,NULL);accept(p,"}");Stmt*tail=s;while(accept(p,"eif")){Stmt*q=st(S_IF);q->e=parse_expr(p,1);expect(p,"{");q->body=parse_block(p,"}",NULL,NULL);accept(p,"}");tail->alt=q;tail=q;}if(accept(p,"else")){Stmt*q=st(S_IF);if(!eq(p,"{"))q->e=parse_expr(p,1);expect(p,"{");q->body=parse_block(p,"}",NULL,NULL);accept(p,"}");tail->alt=q;}return s;}
    if(accept(p,"whilst")){Stmt*s=st(S_WHILE);s->e=parse_expr(p,1);expect(p,"{");s->body=parse_block(p,"}",NULL,NULL);accept(p,"}");return s;}
    if(accept(p,"for")){Stmt*s=st(S_FOR);s->name=take(p).s;expect(p,":");s->e=parse_expr(p,2);expect(p,",");s->e2=parse_expr(p,2);expect(p,"<");s->body=parse_block(p,">",NULL,NULL);accept(p,">");return s;}
    if(accept(p,"stop"))return st(S_STOP);
    if(accept(p,"return")){Stmt*s=st(S_RETURN);s->e=parse_expr(p,1);return s;}
    if(cur(p)->k==T_ID&&p->t->v[p->t->p+1].s&&!strcmp(p->t->v[p->t->p+1].s,":")){Stmt*s=st(S_ASSIGN);s->name=take(p).s;take(p);s->e=parse_expr(p,1);return s;}
    Stmt*s=st(S_EXPR);s->e=parse_expr(p,1);return s;
}
static Stmt *parse_block(Parser*p,const char*end1,const char*end2,const char*end3){Stmt*head=NULL,*tail=NULL;while(cur(p)->k!=T_EOF&&!eq(p,end1?end1:"\1")&&!eq(p,end2?end2:"\1")&&!eq(p,end3?end3:"\1")){int old=p->t->p;Stmt*s=parse_one(p);if(!head)head=s;else tail->next=s;tail=s;if(p->failed)break;if(old==p->t->p){error(p,"parser travado");break;}}return head;}

static int truth(Val v){if(v.t==V_NIL)return 0;if(v.t==V_BOOL)return v.boolean;if(v.t==V_NUM)return v.num!=0;if(v.t==V_STR)return v.str&&*v.str;return 1;}
static char *to_string(Val v){char b[128];switch(v.t){case V_NIL:return strdup("no");case V_BOOL:return strdup(v.boolean?"True":"false");case V_NUM:snprintf(b,sizeof(b),"%.15g",v.num);return strdup(b);case V_STR:return strdup(v.str?v.str:"");case V_LIST:return strdup("[lista]");case V_FUNC:return strdup("[funcao]");}return strdup("?");}
static int g_shutdown=0;
static Val eval(Expr*x,Env*e);
static void printv(Val v){if(v.t==V_LIST){printf("[");for(int i=0;i<v.list->n;i++){if(i)printf(", ");if(v.list->keys[i])printf("%s:",v.list->keys[i]);printv(v.list->items[i]);}printf("]");}else{char*s=to_string(v);printf("%s",s);free(s);}}
/* Converte os marcadores mais comuns de Lua patterns para POSIX regex. */
static char *lua_pattern_to_regex(const char *p) {
    size_t cap=strlen(p)*8+32, n=0; char *o=malloc(cap); if(!o)exit(2);
    for(size_t i=0;p[i];i++) {
        if(p[i]=='[') {
            o[n++]='['; i++; int hyphen=0;
            for(;p[i] && p[i]!=']';i++) {
                if(p[i]=='%' && p[i+1]) { char c=p[++i];
                    if(c=='-'){hyphen=1;continue;}
                    if(c=='%'){o[n++]='%';continue;}
                    if(c=='d'){memcpy(o+n,"0-9",3);n+=3;continue;}
                    if(c=='s'){memcpy(o+n,"[:space:]",9);n+=9;continue;}
                    o[n++]=c;
                } else o[n++]=p[i];
            }
            if(hyphen)o[n++]='-';
            if(p[i]==']')o[n++]=']'; else i--;
        } else if(p[i]=='%' && p[i+1]) {
            char c=p[++i]; const char *r=NULL;
            switch(c){case 'd':r="[0-9]";break;case 'D':r="[^0-9]";break;case 's':r="[[:space:]]";break;case 'S':r="[^[:space:]]";break;case 'w':r="[[:alnum:]_]";break;case 'W':r="[^[:alnum:]_]";break;case 'a':r="[[:alpha:]]";break;case 'A':r="[^[:alpha:]]";break;case 'l':r="[[:lower:]]";break;case 'u':r="[[:upper:]]";break;case 'p':r="[[:punct:]]";break;case 'c':r="[[:cntrl:]]";break;default:break;}
            if(r){size_t z=strlen(r);memcpy(o+n,r,z);n+=z;}else {if(strchr(".^$*+?()[]{}|\\",c))o[n++]='\\';o[n++]=c;}
        } else if(p[i]=='-' && p[i+1]=='?') {o[n++]='?';i++;}
        else if(p[i]=='-' && p[i+1] && p[i+1]!='-') {o[n++]='*';}
        else { if(p[i]=='\\')o[n++]='\\'; o[n++]=p[i]; }
    }
    o[n]=0; return o;
}
static Val match_value(Val text, Val pattern) {
    if(text.t!=V_STR||pattern.t!=V_STR)return nilv();
    char *rx=lua_pattern_to_regex(pattern.str); regex_t re;
    if(regcomp(&re,rx,REG_EXTENDED)!=0){free(rx);return nilv();} free(rx);
    size_t count=re.re_nsub+1; if(count>32)count=32; regmatch_t m[32];
    int rc=regexec(&re,text.str, count,m,0); regfree(&re); if(rc!=0)return nilv();
    Val out=listv();
    for(size_t i=1;i<count;i++) if(m[i].rm_so>=0) {
        char *part=dup_n(text.str+m[i].rm_so,(size_t)(m[i].rm_eo-m[i].rm_so));
        if(out.list->n==out.list->cap){out.list->cap=out.list->cap?out.list->cap*2:4;out.list->items=realloc(out.list->items,sizeof(Val)*out.list->cap);out.list->keys=realloc(out.list->keys,sizeof(char*)*out.list->cap);}
        out.list->keys[out.list->n]=NULL;out.list->items[out.list->n++]=strv(part);free(part);
    }
    return out;
}
static Val eval(Expr*x,Env*e){
    if(!x)return nilv();
    if(x->t==E_VAL)return copyv(x->val);
    if(x->t==E_VAR){Val*v=getvar(e,x->name);if(!v){fprintf(stderr,"NEX: variavel '%s' nao definida\n",x->name);return nilv();}return copyv(*v);}
    if(x->t==E_LIST){Val v=listv();for(int i=0;i<x->n;i++){List*l=v.list;if(l->n==l->cap){l->cap=l->cap?l->cap*2:8;l->items=realloc(l->items,sizeof(Val)*l->cap);l->keys=realloc(l->keys,sizeof(char*)*l->cap);}l->keys[l->n]=x->keys[i];l->items[l->n++]=eval(x->args[i],e);}return v;}
    if(x->t==E_INDEX){Val*v=getvar(e,x->name);if(!v||v->t!=V_LIST)return nilv();if(!x->a)return copyv(*v);int i=(int)eval(x->a,e).num-1;if(i<0||i>=v->list->n)return nilv();Val q=copyv(v->list->items[i]);if(x->b&&q.t==V_LIST){int j=(int)eval(x->b,e).num-1;if(j>=0&&j<q.list->n)return copyv(q.list->items[j]);return nilv();}return q;}
    if(x->t==E_CALL){
        if(!strcmp(x->name,"line")){return x->n?eval(x->args[0],e):nilv();}
        if(!strcmp(x->name,"sys")){
            if(x->n && x->args[0]->t==E_VAR && !strcmp(x->args[0]->name,"clear")){printf("\033[2J\033[H");fflush(stdout);return nilv();}
            if(x->n && x->args[0]->t==E_VAR && !strcmp(x->args[0]->name,"shutdown")){g_shutdown=1;return nilv();}
            if(x->n && x->args[0]->t==E_CALL && !strcmp(x->args[0]->name,"command")){
                Val cmd=x->args[0]->n?eval(x->args[0]->args[0],e):nilv();if(cmd.t==V_STR){fflush(NULL);system(cmd.str);}else fprintf(stderr,"NEX: sys<command<...>> espera uma string\n");return nilv();
            }
            fprintf(stderr,"NEX: operacao sys desconhecida\n");return nilv();
        }
        if(!strcmp(x->name,"print")){for(int i=0;i<x->n;i++){if(i)printf(" ");Val v=eval(x->args[i],e);printv(v);}printf("\n");return nilv();}
        if(!strcmp(x->name,"read")){if(x->n&&x->args[0]->t==E_BIN&&x->args[0]->a&&x->args[0]->a->t==E_CALL&&!strcmp(x->args[0]->a->name,"line"))return eval(x->args[0],e);char b[4096];if(!fgets(b,sizeof(b),stdin))return nilv();b[strcspn(b,"\r\n")]=0;if(x->n&&x->args[0]->t==E_CALL&&!strcmp(x->args[0]->name,"to"))return numv(strtod(b,NULL));return strv(b);}
        if(!strcmp(x->name,"to")){Val v=x->n?eval(x->args[0],e):nilv();if(v.t==V_NUM)return v;return numv(v.t==V_STR?strtod(v.str,NULL):0);}
        Val*f=getvar(e,x->name);if(!f||f->t!=V_FUNC){fprintf(stderr,"NEX: funcao '%s' nao definida\n",x->name);return nilv();}
        Env local={.parent=e};Func*fn=f->fn;for(int i=0;i<fn->n;i++)setvar(&local,fn->params[i],i<x->n?eval(x->args[i],e):nilv());
        extern int execute(Stmt*,Env*,Val*);Val ret=nilv();execute(fn->body,&local,&ret);return ret;
    }
    if(x->t==E_BIN){Val a=eval(x->a,e);if(!strcmp(x->op,"un-"))return numv(-a.num);
        if(!strcmp(x->op,":") && x->a && x->a->t==E_CALL && !strcmp(x->a->name,"line") && x->b && x->b->t==E_CALL && !strcmp(x->b->name,"m")) {
            Val pat=x->b->n?eval(x->b->args[0],e):nilv(); return match_value(a,pat);
        }
        Val b=eval(x->b,e);
        if(!strcmp(x->op,":")||!strcmp(x->op,"==")){if(a.t==V_NUM&&b.t==V_NUM)return boolv(a.num==b.num);char*as=to_string(a),*bs=to_string(b);int z=!strcmp(as,bs);free(as);free(bs);return boolv(z);}
        if(!strcmp(x->op,"!=")){char*as=to_string(a),*bs=to_string(b);int z=strcmp(as,bs)!=0;free(as);free(bs);return boolv(z);}
        if(!strcmp(x->op,">>")||!strcmp(x->op,">>:")||!strcmp(x->op,"<<")||!strcmp(x->op,"<<:")){double aa=a.t==V_NUM?a.num:0,bb=b.t==V_NUM?b.num:0;return boolv(!strcmp(x->op,">>")?aa>bb:!strcmp(x->op,">>:")?aa>=bb:!strcmp(x->op,"<<")?aa<bb:aa<=bb);}
        if(!strcmp(x->op,"+")){if(a.t==V_STR||b.t==V_STR){char*as=to_string(a),*bs=to_string(b);char*r=malloc(strlen(as)+strlen(bs)+1);strcpy(r,as);strcat(r,bs);Val v=strv(r);free(as);free(bs);free(r);return v;}return numv(a.num+b.num);}
        if(!strcmp(x->op,"-"))return numv(a.num-b.num);if(!strcmp(x->op,"*"))return numv(a.num*b.num);if(!strcmp(x->op,"/"))return numv(b.num?a.num/b.num:0);if(!strcmp(x->op,"%"))return numv(b.num?fmod(a.num,b.num):0);
    }return nilv();
}
enum { FLOW_NORMAL,FLOW_STOP,FLOW_RETURN };
int execute(Stmt*s,Env*e,Val*out){for(;s;s=s->next){switch(s->t){
    case S_ASSIGN:setvar(e,s->name,eval(s->e,e));break;
    case S_EXPR:eval(s->e,e);if(g_shutdown)return FLOW_RETURN;break;
    case S_FUNC:{Val v={.t=V_FUNC};v.fn=calloc(1,sizeof(Func));v.fn->params=s->params;v.fn->n=s->np;v.fn->body=s->body;setvar(e,s->name,v);break;}
    case S_IF:{if(!s->e||truth(eval(s->e,e))) {int f=execute(s->body,e,out);if(f)return f;}else if(s->alt){int f=execute(s->alt,e,out);if(f)return f;}break;}
    case S_WHILE:{int guard=0;while(truth(eval(s->e,e))){int f=execute(s->body,e,out);if(f==FLOW_RETURN)return f;if(f==FLOW_STOP)break;if(++guard>10000000){fprintf(stderr,"NEX: limite de seguranca do loop atingido\n");break;}}break;}
    case S_FOR:{double a=eval(s->e,e).num,b=eval(s->e2,e).num;for(double i=a;i<=b;i++){setvar(e,s->name,numv(i));int f=execute(s->body,e,out);if(f==FLOW_RETURN)return f;if(f==FLOW_STOP)break;}break;}
    case S_STOP:return FLOW_STOP;
    case S_RETURN:*out=s->e?eval(s->e,e):nilv();return FLOW_RETURN;
}}return FLOW_NORMAL;}

int nex_execute_source(const char *source) {
    if (!source) return 1;
    g_shutdown = 0;
    Tokens t = lex(source);
    Parser p = {.t = &t};
    Stmt *program = parse_block(&p, NULL, NULL, NULL);
    if (p.failed) return 1;
    Env global = {0};
    Val out = nilv();
    execute(program, &global, &out);
    return p.failed ? 1 : 0;
}
