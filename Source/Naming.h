/* Shared, non-fatal naming diagnostics. Only keyword spellings are normalized.
   User symbols retain their exact bytes for declaration and lookup. */
#ifndef ROBIX_NAMING_H
#define ROBIX_NAMING_H
#include "Kernel.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void (*rx_name_diagnostic)(const char *, size_t, size_t, size_t, int, const char *, const char *, const char *);

static void rx_name_warning(const char *file, size_t line, size_t column, size_t width,
                            int rule, const char *format, ...) {
    char message[512];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(message, sizeof message, format, arguments);
    va_end(arguments);
    if (rx_name_diagnostic) rx_name_diagnostic(file, line, column, width, rule, message, NULL, NULL);
    else fprintf(stderr, "%s:%zu:%zu: warning [03.%02d] %s\n", file, line, column, rule, message);
}

typedef struct {
    char *word;
    size_t offset, line, column;
    int handled;
} RxToken;

static int rx_lower(int c) { return c >= 'a' && c <= 'z'; }
static int rx_upper(int c) { return c >= 'A' && c <= 'Z'; }
static int rx_digit(int c) { return c >= '0' && c <= '9'; }
static int rx_letter(int c) { return rx_lower(c) || rx_upper(c); }
static int rx_ident_start(int c) { return rx_letter(c) || c == '_'; }
static int rx_ident(int c) { return rx_letter(c) || rx_digit(c) || c == '_'; }
static int rx_equal_fold(const char *a, const char *b) {
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { ++a; ++b; }
    return !*a && !*b;
}
static void *rx_resize(void *p, size_t n) {
    void *result = realloc(p, n);
    if (!result) { fputs("Robix: out of memory\n", stderr); exit(1); }
    return result;
}
static int rx_known_word(const char *s, size_t n) {
    static const char *const words[] = {"Var","Const","Mut","Ref","Ptr","Async","Struct","Enum","Extern","Asm",
        "Int","UInt","Bool","Char","LLVM","HTTP","HTTPS","SIMD","API","IO","ID","URL","UTF","ASCII","CPU","GPU","ABI","IR",
        "OS","BIOS","DMA","SDK","LLVMIR","ELF","PE","COFF","AST","JSON","REPL","FFI","UI","CLI","PC","IDE","JIT","AOT",
        "CDB","CRT","GDB","GUID","TLS","TCP","UDP","EOF","UTF8","X64","ARM64",NULL};
    for (int i=0; words[i]; ++i)
        if (strlen(words[i]) == n && !strncmp(s, words[i], n)) return 1;
    return 0;
}
static const char *rx_unclear(const char *name) {
    static const char *const shortForms[][2] = {
        {"tmp","temporary"}, {"mgr","manager"}, {"cfg","configuration"}, {"ctx","context"},
        {"cnt","count"}, {"usr","user"}, {"val","value"}, {"fn","function"}, {"str","string"},
        {"buf","buffer"}, {"obj","object"}, {"proc","process"}, {"hndlr","handler"}, {"dat","data"}
    };
    const char *s = name;
    while (*s) {
        if (!rx_letter(*s)) { ++s; continue; }
        const char *end = s+1;
        if (rx_upper(*s) && rx_upper(*end)) {
            while (rx_upper(*end) && !rx_lower(end[1])) ++end;
        } else while (rx_lower(*end)) ++end;
        size_t n = (size_t)(end-s);
        if (!rx_known_word(s,n)) {
            for (size_t i=0; i<sizeof shortForms/sizeof *shortForms; ++i) {
                const char *key = shortForms[i][0];
                if (strlen(key) != n) continue;
                size_t j=0;
                while (j<n && tolower((unsigned char)s[j]) == key[j]) ++j;
                if (j==n) return shortForms[i][1];
            }
        }
        s=end;
    }
    return NULL;
}
static int rx_style_ok(const char *name, int style) {
    if (style==2) {
        if (!rx_upper(*name)) return 0;
        for (const char *s=name; *s; ++s)
            if (!(rx_upper(*s) || rx_digit(*s) || (*s=='_' && s[1] && s[1]!='_'))) return 0;
        return 1;
    }
    if (style==0 ? !rx_upper(*name) : !rx_lower(*name)) return 0;
    for (const char *s=name; *s; ++s)
        if (!(rx_letter(*s) || rx_digit(*s))) return 0;
    for (const char *start=name; *start;) {
        if (!rx_upper(*start)) { ++start; continue; }
        const char *end=start+1;
        while (rx_upper(*end)) ++end;
        if (end-start>1 && rx_lower(*end)) --end;
        if (end-start>1 && !rx_known_word(start,(size_t)(end-start))) return 0;
        start=end;
    }
    return 1;
}

static int rx_style_suggestion(const char *word, int style, char result[256]) {
    size_t length=0;
    int boundary=1;
    if (strlen(word)>=128) return 0;
    for (const char *s=word; *s; ++s) {
        if (*s=='_') { boundary=1; continue; }
        if (style==2 && length && (boundary || (rx_upper(*s) &&
                (rx_lower(s[-1]) || (rx_upper(s[-1]) && rx_lower(s[1])))))) result[length++]='_';
        int upper=style==2 || (style==0 && !length) || (boundary && length);
        const char letter=(char)(upper ? toupper((unsigned char)*s) :
                                 (!length ? tolower((unsigned char)*s) : *s));
        result[length++]=letter;
        boundary=0;
    }
    result[length]=0;
    return strcmp(result,word) && rx_style_ok(result,style);
}
static void rx_name(const char *file, RxToken *t, const char *role, int rule, int style) {
    const char *word=t->word;
    if (!rx_ident_start(*word) || !strcmp(word,"_")) return;
    if(t->handled==2) return; /* Explicit external spelling. */
    t->handled=1;
    if (!rx_style_ok(word,style)) {
        char suggestion[256];
        const char *convention=style==0?"PascalCase":style==1?"camelCase":"UPPER_SNAKE_CASE";
        if (rx_style_suggestion(word,style,suggestion))
            rx_name_warning(file,t->line,t->column,strlen(word),rule,"%s '%s' should use %s; try '%s'",role,word,convention,suggestion);
        else rx_name_warning(file,t->line,t->column,strlen(word),rule,"%s '%s' should use %s",role,word,convention);
    }
    const char *replacement=rx_unclear(word);
    if (replacement)
        rx_name_warning(file,t->line,t->column,strlen(word),16,"%s '%s': spell out '%s'",role,word,replacement);
    else if (word[0] && !word[1] && rule!=4 && rule!=7 && rule!=8)
        rx_name_warning(file,t->line,t->column,strlen(word),13,"choose a descriptive %s name instead of '%s'",role,word);
}
static void rx_filename(const char *path) {
    const char *base=path;
    for(const char *s=path; *s; ++s) if(*s=='/' || *s==92) base=s+1;
    size_t n=strlen(base);
    if(n>=8 && !strcmp(base+n-8,".test.rx")) n-=8;
    else if(n>=3 && !strcmp(base+n-3,".rx")) n-=3;
    else return;
    char *stem=(char*)rx_resize(NULL,n+1);
    memcpy(stem,base,n); stem[n]=0;
    if(!rx_style_ok(stem,0))
        rx_name_warning(path,1,1,n,11,"source filename '%s' should use PascalCase",base);
    free(stem);
}
static const char *rx_keyword(const char *word) {
    static const char *const words[]={RX_RESERVED_WORDS(RX_WORD_STRING) RX_ACTIVE_CONTEXTUAL_WORDS(RX_WORD_STRING) NULL};
    for(int i=0;words[i];++i) if(rx_equal_fold(word,words[i])) return words[i];
    return NULL;
}
static void rx_keyword_case(const char *file, char *source, RxToken *t, const char *kw) {
    if (strcmp(t->word,kw)) {
        if (rx_name_diagnostic) {
            char message[160];
            snprintf(message,sizeof message,"keyword '%s' should be '%s'",t->word,kw);
            rx_name_diagnostic(file,t->line,t->column,strlen(t->word),1,message,kw,t->word);
        } else rx_name_warning(file,t->line,t->column,strlen(t->word),1,"keyword '%s' should be '%s'",t->word,kw);
        memcpy(source+t->offset,kw,strlen(kw));
        memcpy(t->word,kw,strlen(kw)+1);
    }
}
static RxToken *rx_tokens(char *source, size_t *count) {
    size_t capacity=64, line=1, column=1;
    size_t i=strncmp(source,"\xef\xbb\xbf",3)==0 ? 3 : 0;
    RxToken *items=(RxToken*)rx_resize(NULL,capacity*sizeof *items);
    while(source[i]) {
        size_t start=i, atLine=line, atColumn=column;
        unsigned char c=(unsigned char)source[i++];
        int trivia=isspace(c);
        if (c=='/' && (source[i]=='/' || source[i]=='*')) {
            int block=source[i++]=='*';
            while(source[i] && (block ? !(source[i]=='*' && source[i+1]=='/') : source[i]!='\n')) ++i;
            if(block && source[i]) i+=2;
            trivia=1;
        } else if(c=='"' || c==39) {
            while(source[i] && source[i]!=c) { if(source[i]=='\\' && source[i+1]) ++i; ++i; }
            if(source[i]) ++i;
        } else if(rx_ident(c)) while(rx_ident((unsigned char)source[i])) ++i;
        for(size_t j=start;j<i;++j) {
            if(source[j]=='\n') { ++line; column=1; }
            else if(source[j]!='\r' && ((unsigned char)source[j]&0xc0)!=0x80) ++column;
        }
        if(trivia) continue;
        if(*count+4>=capacity) { capacity*=2; items=(RxToken*)rx_resize(items,capacity*sizeof *items); }
        RxToken *t=&items[(*count)++];
        t->word=(char*)rx_resize(NULL,i-start+1);
        memcpy(t->word,source+start,i-start); t->word[i-start]=0;
        t->offset=start; t->line=atLine; t->column=atColumn; t->handled=0;
    }
    for(size_t j=0;j<3;++j) { RxToken *t=&items[*count+j]; t->word=(char*)""; t->handled=0; }
    return items;
}
static int rx_fold_order(const void *lhs,const void *rhs) {
    const char *a=*(const char *const *)lhs, *b=*(const char *const *)rhs;
    while(*a && *b) {
        int diff=tolower((unsigned char)*a)-tolower((unsigned char)*b);
        if(diff) return diff;
        ++a; ++b;
    }
    return (unsigned char)*a-(unsigned char)*b;
}
static int rx_exact_order(const void *a,const void *b) {
    int folded=rx_fold_order(a,b);
    return folded?folded:strcmp(*(const char *const *)a,*(const char *const *)b);
}
static void rx_reference_case(RxToken *t,size_t n,const char *file) {
    const char **names=(const char**)rx_resize(NULL,(n+1)*sizeof *names);
    size_t count=0;
    for(size_t i=0;i<n;++i) if(t[i].handled>0) names[count++]=t[i].word;
    qsort(names,count,sizeof *names,rx_exact_order);
    for(size_t i=1;i<n;++i) {
        const char *word=t[i].word, *prev=t[i-1].word;
        if(t[i].handled || !(rx_letter(*word) || *word=='_') || rx_keyword(word) || rx_kernel_primitive(word)) continue;
        if(strcmp(prev,"Return") && strcmp(prev,"=") && strcmp(prev,"(") && strcmp(prev,",") && strcmp(prev,".")) continue;
        if(bsearch(&word,names,count,sizeof *names,rx_exact_order)) continue;
        const char *const *match=(const char *const*)bsearch(&word,names,count,sizeof *names,rx_fold_order);
        if(match) rx_name_warning(file,t[i].line,t[i].column,strlen(word),18,
            "'%s' differs in case from '%s'; lookup is case-sensitive",word,*match);
    }
    free(names);
}
static size_t rx_generic_names(const char *file, RxToken *tokens, size_t index, size_t count) {
    for (++index; index<count && strcmp(tokens[index].word,">"); ++index) {
        if (strcmp(tokens[index-1].word,"<") && strcmp(tokens[index-1].word,",")) continue;
        if (!strcmp(tokens[index].word,"Const")) {
            tokens[index++].handled=1;
            if (index==count || !strcmp(tokens[index].word,">")) break;
        }
        rx_name(file,&tokens[index],"generic parameter",4,0);
    }
    return index<count ? index+1 : index;
}

static void rx_scan_names(char *source,const char *file) {
    size_t n=0,depth=0;
    RxToken *t=rx_tokens(source,&n);
    /* Scope kind: ordinary, aggregate, enum or assembly. */
    int *scope=(int*)calloc(n+2,sizeof(int));
    if(!scope) exit(1);
    int pending=0, imported=0;
    for(size_t i=0;i<n;++i) {
        const char *w=t[i].word, *prev=i?t[i-1].word:"";
        if(!strcmp(w,"{")) { int parent=scope[depth]; ++depth; scope[depth]=parent==3?3:pending; pending=0; continue; }
        if(!strcmp(w,"}")) { if(depth) --depth; continue; }
        if(scope[depth]==3) { t[i].handled=-1; continue; }
        if(t[i].handled) continue;
        if(!strcmp(w,";")) { pending=0; continue; }
        if(!strcmp(w,"[") && !strcmp(t[i+1].word,"ExternalName") && !strcmp(t[i+2].word,"]")) {
            size_t declaration=i+3;
            if(declaration<n) {
                const char *next=rx_keyword(t[declaration].word);
                int named=next && (!strcmp(next,"Function") || !strcmp(next,"Class") || !strcmp(next,"Struct") ||
                    !strcmp(next,"Interface") || !strcmp(next,"Enum") || !strcmp(next,"Property") ||
                    !strcmp(next,"Const") || !strcmp(next,"Var"));
                size_t target=declaration+(named?1:0);
                if(target<n) t[target].handled=2;
                for(size_t j=i;j<=i+2;++j) memset(source+t[j].offset,' ',strlen(t[j].word));
                i+=2;
                continue;
            }
        }
        if(scope[depth]==2 && (!strcmp(prev,"{") || !strcmp(prev,","))) {
            rx_name(file,&t[i],"enumeration member",6,0); continue;
        }
        if(!strcmp(prev,"@") || (!strcmp(prev,"[") && (i==1 || !strcmp(t[i-2].word,";") || !strcmp(t[i-2].word,"{")))) {
            rx_name(file,&t[i],"attribute",6,0); continue;
        }
        const char *kw=rx_keyword(w);
        if(!kw) continue;
        /* The frontend resolves these contextual positions. Preserve ordinary
           spellings here, where accessor and expression context is unavailable. */
        if(strcmp(kw,w) && (!strcmp(kw,"Get") || !strcmp(kw,"Set") || !strcmp(kw,"Where") ||
            !strcmp(kw,"Operator") || !strcmp(kw,"Variadic") || !strcmp(kw,"Protected") ||
            !strcmp(kw,"Internal") || !strcmp(kw,"This") || !strcmp(kw,"Base") ||
            !strcmp(kw,"LanguageProfile"))) continue;
        int statement=!i || !strcmp(prev,"{") || !strcmp(prev,"}") || !strcmp(prev,";") ||
            !strcmp(prev,"]") || rx_equal_fold(prev,"Extern") || rx_equal_fold(prev,"Infix") || rx_equal_fold(prev,"Const") ||
            rx_equal_fold(prev,"Async") || rx_equal_fold(prev,"Mut") ||
            rx_equal_fold(prev,"Abstract") || rx_equal_fold(prev,"Sealed") ||
            rx_equal_fold(prev,"Virtual") || rx_equal_fold(prev,"Override") ||
            rx_equal_fold(prev,"Static") || rx_equal_fold(prev,"Private") || rx_equal_fold(prev,"Public") ||
            rx_equal_fold(prev,"Protected") || rx_equal_fold(prev,"Internal") || rx_equal_fold(prev,"Operator");
        if (statement && strcmp(kw,w) && !strcmp(t[i+1].word,"=")) continue;
        if(!statement && strcmp(kw,w)) {
            int expression=!strcmp(prev,"(") || !strcmp(prev,"=") || !strcmp(prev,",") || !strcmp(prev,"Return");
            int literal=expression && (!strcmp(kw,"True") || !strcmp(kw,"False") || !strcmp(kw,"Unsafe"));
            int intrinsic=i>=2 && !strcmp(prev,"(") && !strcmp(t[i-2].word,"Unsafe") &&
                (!strcmp(kw,"Load") || !strcmp(kw,"Store"));
            int type=!strcmp(prev,":") && (!strcmp(kw,"Ptr") || !strcmp(kw,"Function"));
            if(!literal && !intrinsic && !type) continue;
            int declared=0;
            for(size_t j=0;j<i;++j) if(t[j].handled && !strcmp(t[j].word,w)) { declared=1; break; }
            if(declared) continue;
            rx_keyword_case(file,source,&t[i],kw);
            continue;
        }
        if(!statement && (!strcmp(prev,".") || !strcmp(prev,"=") || !strcmp(prev,"Return"))) continue;
        rx_keyword_case(file,source,&t[i],kw);
        RxToken *name=&t[i+1];
        size_t after=i+2;
        if(!strcmp(kw,"Type") && statement && !strcmp(t[i+2].word,"=")) {
            rx_name(file,name,"type alias",2,0);
        } else if(!strcmp(kw,"Class") || !strcmp(kw,"Struct") || !strcmp(kw,"Interface") || !strcmp(kw,"Enum")) {
            rx_name(file,name,"type",2,0); pending=!strcmp(kw,"Enum")?2:1;
        } else if(!strcmp(kw,"Function") || !strcmp(kw,"Constructor") || !strcmp(kw,"Destructor")) {
            if(!statement && !strcmp(name->word,"(")) continue;
            int foreign=i && (rx_equal_fold(prev,"Extern") || (i>=2 && rx_equal_fold(t[i-2].word,"Extern") &&
                (prev[0]=='"' || !strcmp(prev,"Cdecl") || !strcmp(prev,"Win64") || !strcmp(prev,"SysV64"))));
            if(!strcmp(kw,"Function")) {
                if(foreign) name->handled=1;
                else rx_name(file,name,scope[depth]==1?"method":"function",3,0);
            } else after=i+1;
            if(!strcmp(t[after].word,"<")) after=rx_generic_names(file,t,after,n);
            if(!strcmp(t[after].word,"(")) {
                int parens=1;
                for(size_t j=after+1;j<n && parens;++j) {
                    if(!strcmp(t[j].word,"(")) ++parens;
                    else if(!strcmp(t[j].word,")")) --parens;
                    else if(parens==1 && !strcmp(t[j+1].word,":"))
                        rx_name(file,&t[j],"parameter",8,1);
                }
            }
        } else if(!strcmp(kw,"Var") || !strcmp(kw,"Let")) {
            const int field=scope[depth]==1 && !strcmp(kw,"Var");
            rx_name(file,name,field?"field":"variable",field?9:7,1);
        }
        else if(!strcmp(kw,"Const") && !rx_equal_fold(name->word,"Function")) rx_name(file,name,"constant",10,2);
        else if(!strcmp(kw,"Property")) rx_name(file,name,"property",3,0);
        else if(!strcmp(kw,"Attribute")) rx_name(file,name,"attribute",6,0);
        else if(!strcmp(kw,"Asm")) pending=3;
        else if(!strcmp(kw,"Namespace") || !strcmp(kw,"Module") || !strcmp(kw,"Import") || !strcmp(kw,"Package") || !strcmp(kw,"Project")) {
            size_t j=i+1;
            if(!strcmp(kw,"Import")) {
                imported=1;
                if(j<n && rx_equal_fold(t[j].word,"Syntax") && rx_ident_start(t[j+1].word[0])) {
                    rx_keyword_case(file,source,&t[j],"Syntax");
                    ++j;
                }
            }
            do {
                rx_name(file,&t[j],!strcmp(kw,"Project")?"project":"package or namespace",!strcmp(kw,"Project")?11:5,0);
                if(strcmp(t[j+1].word,".") || (j+2<n && !rx_ident_start(t[j+2].word[0]))) break;
                j+=2;
            } while(j<n);
            if(j<n && (!strcmp(kw,"Import") || !strcmp(kw,"Package"))) {
                ++j;
                if(j+1<n && !strcmp(t[j].word,".")) {
                    ++j;
                    if(!strcmp(t[j].word,"*")) ++j;
                    else if(!strcmp(t[j].word,"{")) {
                        while(j<n && strcmp(t[j].word,"}") && strcmp(t[j].word,";")) ++j;
                        if(j<n && !strcmp(t[j].word,"}")) ++j;
                    }
                }
                if(j+1<n && rx_equal_fold(t[j].word,"Version")) {
                    rx_keyword_case(file,source,&t[j],"Version");
                    j+=2;
                }
                if(j+1<n && !strcmp(kw,"Import") && rx_equal_fold(t[j].word,"As")) {
                    rx_keyword_case(file,source,&t[j],"As");
                    rx_name(file,&t[j+1],"package alias",5,0);
                } else if(j+1<n && !strcmp(kw,"Package") && rx_equal_fold(t[j].word,"Edition")) {
                    rx_keyword_case(file,source,&t[j],"Edition");
                }
            }
        }
        if((!strcmp(kw,"Class") || !strcmp(kw,"Struct") || !strcmp(kw,"Interface")) && !strcmp(t[after].word,"<"))
            rx_generic_names(file,t,after,n);
    }
    if(!imported) rx_reference_case(t,n,file);
    free(scope);
    for(size_t i=0;i<n;++i) free(t[i].word);
    free(t);
}
/* Project paths use forward slashes and are absolute. Only directory components
   beneath the selected manifest belong to Robix. Host ancestors are exempt. */
static void rx_project(const char *source_path,const char *manifest) {
#ifdef _MSC_VER
    FILE *input=NULL;
    fopen_s(&input,manifest,"rb");
#else
    FILE *input=fopen(manifest,"rb");
#endif
    if(!input) { fprintf(stderr,"%s: cannot read project names\n",manifest); return; }
    size_t used=0,capacity=4096;
    char *data=(char*)rx_resize(NULL,capacity);
    int byte;
    while((byte=fgetc(input))!=EOF) {
        if(used+1==capacity) { capacity*=2; data=(char*)rx_resize(data,capacity); }
        data[used++]=(char)byte;
    }
    fclose(input);
    data[used]=0;
    rx_scan_names(data,manifest);
    free(data);
    const char *slash=strrchr(manifest,'/');
    size_t prefix=slash?(size_t)(slash-manifest+1):0;
    if(!prefix || strncmp(source_path,manifest,prefix)) return;
    const char *part=source_path+prefix;
    while((slash=strchr(part,'/'))!=NULL) {
        size_t len=(size_t)(slash-part);
        char *dir=(char*)rx_resize(NULL,len+1);
        memcpy(dir,part,len); dir[len]=0;
        if(!rx_style_ok(dir,0))
            rx_name_warning(source_path,1,1,len,12,"managed directory '%s' should use PascalCase",dir);
        free(dir);
        part=slash+1;
    }
}

#endif
