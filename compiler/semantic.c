#include <stdio.h>
#include <string.h>
#include "semantic.h"
#include "catalog.h"

static const TableInfo *table_for_ref(const Query *q, const char *ref) {
    for(int i=0;i<q->table_count;i++) {
        if(strcmp(q->tables[i].alias,ref)==0 || strcmp(q->tables[i].table,ref)==0)
            return catalog_find_table(q->tables[i].table);
    }
    return NULL;
}
static const ColumnInfo *resolve_column(const Query *q, const char *name, char *err, int errsz) {
    char copy[MAX_NAME]; snprintf(copy,sizeof(copy),"%s",name);
    char *dot=strchr(copy,'.');
    if(dot) {
        *dot='\0';
        const TableInfo *t=table_for_ref(q,copy);
        if(!t) { snprintf(err,errsz,"Unknown table/alias '%s' in column '%s'",copy,name); return NULL; }
        const ColumnInfo *c=catalog_find_column(t,dot+1);
        if(!c) snprintf(err,errsz,"Unknown column '%s' in table '%s'",dot+1,t->name);
        return c;
    }
    const ColumnInfo *found=NULL;
    for(int i=0;i<q->table_count;i++) {
        const TableInfo *t=catalog_find_table(q->tables[i].table);
        const ColumnInfo *c=catalog_find_column(t,copy);
        if(c) {
            if(found) { snprintf(err,errsz,"Ambiguous column '%s'; qualify it with a table alias",name); return NULL; }
            found=c;
        }
    }
    if(!found) snprintf(err,errsz,"Unknown column '%s'",name);
    return found;
}
static int check_column(const Query *q,const char *name,char *err,int n) {
    if(strcmp(name,"*")==0)return 1;
    if(strstr(name,".*")) {
        char ref[MAX_NAME]; snprintf(ref,sizeof(ref),"%s",name);
        char *dot=strstr(ref,".*"); *dot='\0';
        if(!table_for_ref(q,ref)){snprintf(err,n,"Unknown table alias '%s'",ref);return 0;}
        return 1;
    }
    return resolve_column(q,name,err,n)!=NULL;
}
int semantic_check(const Query *q, char *error, int error_size) {
    for(int i=0;i<q->table_count;i++) {
        if(!catalog_find_table(q->tables[i].table)) {
            snprintf(error,error_size,"Unknown table '%s'",q->tables[i].table); return 0;
        }
    }
    for(int i=0;i<q->select_count;i++) {
        char item[MAX_NAME]; snprintf(item,sizeof(item),"%s",q->select_items[i].text);
        char *lp=strchr(item,'(');
        if(lp) { char *rp=strrchr(item,')'); if(rp)*rp='\0'; memmove(item,lp+1,strlen(lp+1)+1); }
        if(!check_column(q,item,error,error_size))return 0;
    }
    for(int i=0;i<q->condition_count;i++) {
        Condition c=q->conditions[i];
        if(!check_column(q,c.left,error,error_size))return 0;
        if(!c.right_is_literal && !check_column(q,c.right,error,error_size))return 0;
        if(c.right_is_literal) {
            const ColumnInfo *col=resolve_column(q,c.left,error,error_size);
            if(!col)return 0;
            if(strcmp(c.right_type,"NUMBER")==0 &&
               strcmp(col->type,"INT")!=0 && strcmp(col->type,"FLOAT")!=0) {
                snprintf(error,error_size,"Type mismatch: numeric literal compared with %s column '%s'",col->type,c.left); return 0;
            }
            if(strcmp(c.right_type,"STRING")==0 &&
               strcmp(col->type,"TEXT")!=0) {
                snprintf(error,error_size,"Type mismatch: string literal compared with %s column '%s'",col->type,c.left); return 0;
            }
        }
    }
    for(int i=0;i<q->table_count;i++) if(i>0) {
        if(!check_column(q,q->tables[i].join_left,error,error_size))return 0;
        if(!check_column(q,q->tables[i].join_right,error,error_size))return 0;
    }
    for(int i=0;i<q->group_count;i++)if(!check_column(q,q->group_by[i],error,error_size))return 0;
    for(int i=0;i<q->order_count;i++)if(!check_column(q,q->order_by[i],error,error_size))return 0;
    return 1;
}
