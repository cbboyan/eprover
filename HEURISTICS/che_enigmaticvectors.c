/*-----------------------------------------------------------------------

File  : che_enigmaticvectors.c

Author: Stephan Schultz, AI4REASON

Contents
 
  Copyright 2020 by the authors.
  This code is released under the GNU General Public Licence.
  See the file COPYING in the main CLIB directory for details.
  Run "eprover -h" for contact information.

Changes

<1> Fri 10 Apr 2020 11:14:30 PM CEST

-----------------------------------------------------------------------*/

#define _GNU_SOURCE // for qsort_r

#include <stdlib.h>
#include "che_enigmaticvectors.h"
#include <che_clausesetfeatures.h>
#include <ccl_clausefunc.h>


/*---------------------------------------------------------------------*/
/*                        Global Variables                             */
/*---------------------------------------------------------------------*/

#define DEPTH(info) ((info)->path->current - ((info)->pos ? 1 : 0))
#define ARITY_IDX(f_code)  (MIN(SigFindArity(info->sig,(f_code)), enigma->params->count_arity-1))
#define HASHMAP(enigma,count) (((enigma)->params->unified_hashing) ? (&((enigma)->unified)) : (&((enigma)->count)))

#define FCODE(term) (TermIsDBVar(term) ? 0 : (term)->f_code)

/*---------------------------------------------------------------------*/
/*                      Forward Declarations                           */
/*---------------------------------------------------------------------*/

/*---------------------------------------------------------------------*/
/*                         Internal Functions                          */
/*---------------------------------------------------------------------*/

static __inline__ bool is_goal(FormulaProperties props)
{
   return ((props == CPTypeNegConjecture) ||
           (props == CPTypeConjecture) ||
           (props == CPTypeHypothesis));
}

static int hist_cmp(const long* x, const long* y, long* hist)
{
   return hist[(*y)-1] - hist[(*x)-1];
}

static __inline__ unsigned long hash_sdbm(unsigned long hash, int c)
{
   return (c + (hash << 6) + (hash << 16) - hash);
}

// TODO: use this
static __inline__ unsigned long hash_hash(unsigned long hash, unsigned long c)
{
   while (c) 
   {
      hash = hash_sdbm(hash, c & 0xFFFF);
      c = (c >> 16);
   }
   return hash;
}

static unsigned long hash_update(unsigned long *hash, char* str, DStr_p out)
{
   if (out)
   {
      DStrAppendStr(out, str);
   }

   int c;
   while ((c = *str++))
   {
      *hash = hash_sdbm(*hash, c);
   }

   return *hash;
}

static __inline__ unsigned long hash_base(unsigned long* hash, long base)
{
   *hash = (*hash) % base;
   return *hash;
}

static bool symbol_skolem(char* name)
{
   if (name[0] == 'e') // be fast
   {
      if ((strncmp(name, "esk", 3) == 0) || (strncmp(name, "epred", 5) == 0))
      {
         return true;
      }
   }
   return false;
}

static bool symbol_internal(char* name)
{
   return (name[0] == '$');
}

void DStrAppendType(DStr_p dstdes, Type_p type, TypeBank_p bank, bool anonymous)
{
   assert(type);
   if(TypeIsArrow(type))
   {
      if(problemType == PROBLEM_FO)
      {
         int nr_of_args = type->arity -1;

         if(nr_of_args == 1)
         {
            DStrAppendType(dstdes, type->args[0], bank, anonymous);
            DStrAppendStr(dstdes, ">");
            DStrAppendType(dstdes, type->args[1], bank, anonymous);
         }
         else
         {
            DStrAppendStr(dstdes, "(");
            for(int i=0; i<nr_of_args-1; i++)
            {
               DStrAppendType(dstdes, type->args[i], bank, anonymous);
               DStrAppendStr(dstdes, "*");
            }
            DStrAppendType(dstdes, type->args[nr_of_args-1], bank, anonymous);
            DStrAppendStr(dstdes, ")>");

            DStrAppendType(dstdes, type->args[type->arity-1], bank, anonymous);
         }
      }
      else
      {
         for(int i=0; i<type->arity-1; i++)
         {
            if(TypeIsArrow(type->args[i]))
            {
               DStrAppendStr(dstdes, "(");
            }
            DStrAppendType(dstdes, type->args[i], bank, anonymous);
            if(TypeIsArrow(type->args[i]))
            {
               DStrAppendStr(dstdes, ")");
            }
            DStrAppendStr(dstdes, ">");
         }
         DStrAppendType(dstdes, type->args[type->arity-1], bank, anonymous);
      }
   }
   else
   {
      char* tname = (char*) TypeBankFindTCName(bank, type->f_code);
      if (anonymous && !symbol_internal(tname))
      {
         tname = ENIGMATIC_ANY;
      }
      DStrAppendStr(dstdes, tname);
      if(type->arity)
      {
         DStrAppendStr(dstdes, "(");
         for(int i=0; i<type->arity-1; i++)
         {
            DStrAppendType(dstdes, type->args[i], bank, anonymous);
            DStrAppendStr(dstdes, ",");
         }
         DStrAppendType(dstdes, type->args[type->arity-1], bank, anonymous);
         DStrAppendStr(dstdes, ")");
      }
   }
}

static char* symbol_string(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   FunCode f_code = (term) ? FCODE(term) : info->sig->eqn_code;

   if (f_code == SIG_TRUE_CODE)  { return ENIGMATIC_POS; }
   if (f_code == SIG_FALSE_CODE) { return ENIGMATIC_NEG; }
   if (!f_code) 
   { 
      // lambda bound db variable
      if (!enigma->params->use_types)
      {
         return ENIGMATIC_DB; 
      }
      else
      {
         DStrReset(info->dbstr);
         DStrAppendStr(info->dbstr, ENIGMATIC_DB);
         DStrAppendStr(info->dbstr, ENIGMATIC_TYPE);
         DStrAppendType(info->dbstr, term->type, info->sig->type_bank, enigma->params->anonymous);
         return DStrView(info->dbstr); // the value is valid until the next call of this
      }
   }

   char* name = NULL;
   bool skolem = false;
   if (f_code < 0)
   {
      if (!enigma->params->use_types)
      {
         return ENIGMATIC_VAR;
      }
   }
   else 
   {
      name = SigFindName(info->sig, f_code);
      skolem = symbol_skolem(name);
      if (symbol_internal(name))
      {
         return name;
      }
      if ((!enigma->params->anonymous) && (!enigma->params->use_types) && (!skolem))
      {
         return name;
      }
   }

   NumTree_p* cache = &info->symbol_cache[enigma->params->anonymous][enigma->params->use_types];
   NumTree_p node = NumTreeFind(cache, f_code);
   if (node) 
   {
      return DStrView((DStr_p)node->val1.p_val);
   }
  
   Type_p type = NULL;
   DStr_p dstr = DStrAlloc();
   if (f_code < 0) 
   { 
      Term_p var = VarBankFCodeFind(info->bank->vars, f_code);
      DStrAppendStr(dstr, ENIGMATIC_VAR);
      type = var->type;
   }
   else 
   {
      if (skolem)
      {
         DStrAppendStr(dstr, ENIGMATIC_SKO);
      }
      if (skolem || enigma->params->anonymous)
      {
         int arity = SigFindArity(info->sig, f_code);
         char* prefix = SigIsPredicate(info->sig, f_code) ? "p" : "f"; 
         DStrAppendStr(dstr, prefix);
         DStrAppendInt(dstr, arity);
      }
      else 
      {
         DStrAppendStr(dstr, name);
      }
      type = SigGetType(info->sig, f_code);
   }
   if (enigma->params->use_types)
   {
      DStrAppendStr(dstr, ENIGMATIC_TYPE);
      DStrAppendType(dstr, type, info->sig->type_bank, enigma->params->anonymous);
   }

   NumTreeStore(cache, f_code, (IntOrP)(void*)dstr, (IntOrP)0L);

   return DStrView(dstr);
}

static void update_occurrences(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   FunCode f_code = term->f_code;
   if (TermIsFreeVar(term))
   {
      f_code -= info->var_offset; // clause variable offset
   }
   else if (f_code <= info->sig->internal_symbols)
   {
      return; // ignore internal symbols
   }
   else if (TermIsDBVar(term))
   {
      return; // ignore db variables
   }

   NumTree_p vnode = NumTreeFind(&(info->occs), f_code);
   if (vnode)
   {
      vnode->val1.i_val += 1;
   }
   else
   {
      vnode = NumTreeCellAllocEmpty();
      vnode->key = f_code;
      vnode->val1.i_val = 1;
      NumTreeInsert(&(info->occs), vnode);
      if (TermIsAnyVar(term))
      {
         info->var_distinct++;
      }
   }
}

static void update_feature_inc(NumTree_p* map, unsigned long fid)
{
   NumTree_p node = NumTreeFind(map, fid);
   if (!node) 
   {
      node = NumTreeCellAllocEmpty();
      node->key = fid;
      node->val1.i_val = 0;
      NumTreeInsert(map, node);
   }
   node->val1.i_val++;
}

static void update_feature_max(NumTree_p* map, unsigned long fid, long val)
{
   NumTree_p node = NumTreeFind(map, fid);
   if (!node) 
   {
      node = NumTreeCellAllocEmpty();
      node->key = fid;
      node->val1.i_val = 0;
      NumTreeInsert(map, node);
   }
   node->val1.i_val = MAX(val, node->val1.i_val);
}

static void update_stats(unsigned long fid, EnigmaticInfo_p info, DStr_p fstr)
{
   if (!fstr) { return; }
   StrTree_p node = StrTreeFind(&info->hashes, DStrView(fstr));
   if (!node)
   {
      node = StrTreeStore(&info->hashes, DStrView(fstr), (IntOrP)(long)fid, (IntOrP)0L);
   }
   node->val2.i_val++; // increase the usage ('encounter') counter
}

static void emit_vert(EnigmaticClause_p enigma, EnigmaticInfo_p info, long begin, long len)
{
   unsigned long fid = 0;
   DStr_p fstr = info->collect_hashes ? DStrAlloc() : NULL;
   hash_update(&fid, ENIGMATIC_VERT, fstr);
   for (long i = 0; i < len; i++)
   {
      Term_p path_term = info->path->stack[begin+i].p_val;
      hash_update(&fid, symbol_string(enigma, info, path_term), fstr);
      hash_update(&fid, ENIGMATIC_VERT, fstr);
   }
   hash_base(&fid, enigma->params->base_vert);
   update_feature_inc(HASHMAP(enigma,vert), fid);
   update_stats(fid, info, fstr);
   if (fstr) { DStrFree(fstr); }
}

static void update_verts(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   if (enigma->params->offset_vert < 0) { return; }

   long len = enigma->params->length_vert;
   if ((!TermIsAnyVar(term)) &&
       (!TermIsConst(term)) &&
       ((info->path->current < len) || (len == 0)))
   {
      // not enough symbols yet && not yet the end && not infinite paths
      return;
   }
   if (len == 0)
   {
      len = info->path->current; // infinite paths length
   }
   long begin = info->path->current - len;
   if (begin < 0)
   {
      len += begin;
      begin = 0;
   }

   long min_len = enigma->params->min_length_vert;
   if (enigma->params->all_vert)
   {
      for (long l = min_len; l <= len; l++)
      {
         emit_vert(enigma, info, begin + (len - l), l);
      }
   }
   else if (len >= min_len)
   {
      emit_vert(enigma, info, begin, len);
   }
}
   
static void update_horiz(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   if (enigma->params->offset_horiz < 0) { return; }

   // For phony apps (X @ a1 @ a2): use the head args[0] as root symbol and
   // args[1..n] as children, mirroring how FO encodes f(a1, a2).
   Term_p root = TermIsPhonyApp(term) ? term->args[0] : term;
   int start   = TermIsPhonyApp(term) ? 1 : 0;

   unsigned long fid = 0;
   DStr_p fstr = info->collect_hashes ? DStrAlloc() : NULL;
   hash_update(&fid, ENIGMATIC_HORIZ, fstr);
   hash_update(&fid, symbol_string(enigma, info, root), fstr);
   hash_update(&fid, ENIGMATIC_HORIZ, fstr);
   for (int i = start; i<term->arity; i++)
   {
      hash_update(&fid, symbol_string(enigma, info, term->args[i]), fstr);
      hash_update(&fid, ENIGMATIC_HORIZ, fstr);
   }
   hash_base(&fid, enigma->params->base_horiz);
   update_feature_inc(HASHMAP(enigma,horiz), fid);
   update_stats(fid, info, fstr);
   if (fstr) { DStrFree(fstr); }
}

static void update_counts(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   if (enigma->params->offset_count < 0) { return; }

   unsigned long fid = 0;
   DStr_p fstr = info->collect_hashes ? DStrAlloc() : NULL;
   char* sign = info->pos ? ENIGMATIC_POS : ENIGMATIC_NEG;
   hash_update(&fid, ENIGMATIC_COUNT, fstr);
   hash_update(&fid, sign , fstr);
   hash_update(&fid, symbol_string(enigma, info, term), fstr);
   //hash_symbol(&fid, term->f_code, enigma, info, fstr);
   hash_base(&fid, enigma->params->base_count);
   update_feature_inc(HASHMAP(enigma,counts), fid);
   update_stats(fid, info, fstr);
   if (fstr) { DStrFree(fstr); }
}

static void update_depths(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   if (enigma->params->offset_depth < 0) { return; }

   unsigned long fid = 0;
   DStr_p fstr = info->collect_hashes ? DStrAlloc() : NULL;
   char* sign = info->pos ? ENIGMATIC_POS : ENIGMATIC_NEG;
   hash_update(&fid, ENIGMATIC_DEPTH, fstr);
   hash_update(&fid, sign , fstr);
   hash_update(&fid, symbol_string(enigma, info, term), fstr);
   //hash_symbol(&fid, term->f_code, enigma, info, fstr);
   hash_base(&fid, enigma->params->base_depth);
   update_feature_max(HASHMAP(enigma,depths), fid, DEPTH(info));
   update_stats(fid, info, fstr);
   if (fstr) { DStrFree(fstr); }
}

static void update_paths(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   update_verts(enigma, info, term);
   update_horiz(enigma, info, term);
   update_counts(enigma, info, term);
   update_depths(enigma, info, term);
}

static void update_prios(EnigmaticClause_p enigma, Clause_p clause)
{
   for (int i=0; i<EFC_PRIOS; i++)
   {
      enigma->prios[i] += ecb_prios[i](clause);
   }
}

static void update_arity(EnigmaticClause_p enigma, EnigmaticInfo_p info, long* arity, FunCode f_code)
{
   if (enigma->params->offset_arity < 0) { return; }
   arity[ARITY_IDX(f_code)] += 1;
}

static void update_arities(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   if (TermIsAnyVar(term)) 
   {
      enigma->vars_occs++;
   }
   else if (SigIsPredicate(info->sig, term->f_code))
   {
      update_arity(enigma, info, enigma->arity_pred_occs, term->f_code);
      enigma->preds_occs++;
   }
   else
   {
      update_arity(enigma, info, enigma->arity_func_occs, term->f_code);
      enigma->funcs_occs++;
   }
}

static void update_term(EnigmaticClause_p enigma, EnigmaticInfo_p info, Term_p term)
{
   // For phony apps (X @ a1 @ a2): push the head args[0] onto the path (not
   // the $@_var node) and recurse into args[1..n] only.  This makes the
   // vertical walk at each argument see the actual head symbol as its parent,
   // mirroring FO behaviour where f(a1,a2) puts f on the path above a1/a2.
   Term_p path_node = TermIsPhonyApp(term) ? term->args[0] : term;
   int    start     = TermIsPhonyApp(term) ? 1 : 0;

   PStackPushP(info->path, path_node);
   if (TermIsAnyVar(term) || TermIsConst(term))
   {
      enigma->width++;
      enigma->depth = MAX(enigma->depth, DEPTH(info));
   }
   else
   {
      // For $db_lam(^, body): args[0] is a placeholder DB var carrying no
      // semantic content in untyped mode (always "^" — uniform noise).
      // Skip it; only recurse into args[1] = body.  In typed mode keep
      // visiting it so the bound variable's type is encoded.
      int lam_start = (TermIsLambda(term) && !enigma->params->use_types) ? 1 : start;
      for (int i=lam_start; i<term->arity; i++)
      {
         update_term(enigma, info, term->args[i]);
      }
   }
   enigma->len++;
   update_arities(enigma, info, term);
   update_occurrences(enigma, info, term);
   update_paths(enigma, info, term);
   PStackPop(info->path);
}



static void update_lit(EnigmaticClause_p enigma, EnigmaticInfo_p info, Eqn_p lit)
{
   info->pos = EqnIsPositive(lit);
   
   //PStackPushInt(info->path, info->pos ? SIG_TRUE_CODE : SIG_FALSE_CODE);
   PStackPushP(info->path, info->pos ? info->bank->true_term : info->bank->false_term);
   if (lit->rterm->f_code == SIG_TRUE_CODE || lit->rterm->f_code == SIG_FALSE_CODE)
   {
      update_term(enigma, info, lit->lterm);
      if (info->pos) { enigma->pos_atoms++; } else { enigma->neg_atoms++; }
   }
   else
   {
      //PStackPushInt(info->path, info->sig->eqn_code);
      PStackPushP(info->path, NULL); // NULL encodes equality symbol `$eq`
      enigma->len++; // count equality
      update_term(enigma, info, lit->lterm);
      update_term(enigma, info, lit->rterm);
      if (info->pos) { enigma->pos_eqs++; } else { enigma->neg_eqs++; }
   }
   if (info->pos) { enigma->pos++; } else { enigma->neg++; enigma->len++; }
   enigma->lits++;
   PStackReset(info->path);
}

static void update_clause(EnigmaticClause_p enigma, EnigmaticInfo_p info, Clause_p clause)
{
   info->var_distinct = 0;
   long max_depth = enigma->depth;
   for (Eqn_p lit=clause->literals; lit; lit=lit->next)
   {
      enigma->depth = 0;
      update_lit(enigma, info, lit);
      enigma->avg_lit_depth += enigma->depth; // temporarily the sum of literal depths
      max_depth = MAX(max_depth, enigma->depth);
   }
   enigma->depth = max_depth;
   info->var_offset += (2 * info->var_distinct);
   update_prios(enigma, clause);
   if (enigma->lits == 0) { enigma->lits = 1; } // empty clause handling
   enigma->avg_lit_width = enigma->width / enigma->lits;
   enigma->avg_lit_len = enigma->len / enigma->lits;
}

static void update_hist(long* hist, long count, NumTree_p node)
{
   if (count < 0) { return; }
   int i = node->val1.i_val - 1;
   if (i >= count)
   {
      i = count - 1;
   }
   hist[i]++;
}

static void update_rat(float* rat, long* hist, long count, int div)
{
   int i;
   for (i=0; i<count; i++)
   {
      rat[i] = div ? (float)hist[i] / div : 0;
   }
}

static void update_count(long* count, long* hist, long len)
{
   if (len < 0) { return; }
   int i;
   for (i=0; i<len; i++)
   {
      count[i] = i+1;
   }
   qsort_r(count, len, sizeof(long), 
      (int (*)(const void*, const void*, void*))hist_cmp, hist);
   for (i=0; i<len; i++)
   {
      count[i] = (hist[count[i]-1]) ? count[i] : 0; 
   }
}

static void update_hists(EnigmaticClause_p enigma, EnigmaticInfo_p info)
{
   int vars = 0;
   int funcs = 0;
   int preds = 0;
   NumTree_p node;
   PStack_p stack = NumTreeTraverseInit(info->occs);
   while ((node = NumTreeTraverseNext(stack)))
   { 
      if (node->key < 0) 
      {
         update_hist(enigma->var_hist, enigma->params->count_var, node);
         vars++;
         enigma->vars_count++;
         if (node->val1.i_val == 1) { enigma->vars_unique++; } else { enigma->vars_shared++; }
      }
      else
      {
         if (SigIsPredicate(info->sig, node->key))
         {
            update_hist(enigma->pred_hist, enigma->params->count_sym, node);
            update_arity(enigma, info, enigma->arity_pred_hist, node->key);
            preds++;
            enigma->preds_count++;
            if (node->val1.i_val == 1) { enigma->preds_unique++; } else { enigma->preds_shared++; }
         }
         else
         {
            update_hist(enigma->func_hist, enigma->params->count_sym, node);
            update_arity(enigma, info, enigma->arity_func_hist, node->key);
            funcs++;
            enigma->funcs_count++;
            if (node->val1.i_val == 1) { enigma->funcs_unique++; } else { enigma->funcs_shared++; }
         }
      }
   }
   NumTreeTraverseExit(stack);

   update_count(enigma->var_count, enigma->var_hist, enigma->params->count_var);
   update_count(enigma->func_count, enigma->func_hist, enigma->params->count_sym);
   update_count(enigma->pred_count, enigma->pred_hist, enigma->params->count_sym);

   update_rat(enigma->var_rat, enigma->var_hist, enigma->params->count_var, vars);
   update_rat(enigma->func_rat, enigma->func_hist, enigma->params->count_sym, funcs);
   update_rat(enigma->pred_rat, enigma->pred_hist, enigma->params->count_sym, preds);
}

static void update_finish(EnigmaticClause_p enigma, EnigmaticInfo_p info, long count)
{
   enigma->avg_lit_depth /= enigma->lits;
   update_hists(enigma, info);
   if ((count > 1) && enigma->params->use_prios)
   {
      for (int i=0; i<EFC_PRIOS; i++)
      {
         enigma->prios[i] /= count; // average priorities
      }
   }
}

void EnigmaticClauseBlock(EnigmaticClause_p enigma, Clause_p clause, EnigmaticInfo_p info)
{
   EnigmaticInfoReset(info);
   info->var_offset = 0;
   update_clause(enigma, info, clause);
   update_finish(enigma, info, 1);
}

static long update_parent(EnigmaticVector_p vector, Clause_p parent, long num, 
                          EnigmaticInfo_p info)
{
   if (OutputLevel >= 2)
   {
      fprintf(GlobalOut, "#ENIGMA:PARENT#%ld: ", num);
      ClausePrint(GlobalOut, parent, true);
      fprintf(GlobalOut, "\n");
   }
   if (num == 1)
   {
      if (vector->mother) 
      {
         EnigmaticClauseBlock(vector->mother, parent, info);
         EnigmaticInfoReset(info);
         info->var_offset = 0;
         return 0;
      }
      if ((vector->father) && (vector->spirit))
      {
         // special case when !M & F & S :
         // this would place the first parent to the spirit but the info would
         // be reseted in the next call for res == 2.
         // hence we just skip mother in this case (FIXME: optimal would be 
         // a separate info for spirit)
         return 0;
      }
   }
   if ((num == 2) && (vector->father))
   {
      EnigmaticClauseBlock(vector->father, parent, info);
      EnigmaticInfoReset(info);
      info->var_offset = 0;
      return 0;
   }
   if (vector->spirit)
   {
      update_clause(vector->spirit, info, parent);
      return 1;
   }
   return 0;
}

static void enigmatic_parents(EnigmaticVector_p vector, Clause_p clause, 
                              EnigmaticInfo_p info)
{
   if ((!clause->derivation) || (!(vector->mother || vector->father || vector->spirit)))
   {
      return;
   }
   
   PStackPointer j;
   Clause_p parent;
   PStack_p parents;
   long spirits = 0;

   parents = PStackAlloc();
   EnigmaticExtractParents(clause, parents);
   
   for (j=0; j<PStackGetSP(parents); j++)
   {
      parent = PStackElementP(parents, j);
      spirits += update_parent(vector, parent, j+1, info);
   }
   
   if (spirits)
   {
      update_finish(vector->spirit, info, spirits);
   }

   PStackFree(parents);
}


/*---------------------------------------------------------------------*/
/*                         Exported Functions                          */
/*---------------------------------------------------------------------*/

/*-----------------------------------------------------------------------
//
// Function: EnigmaticExtractParents()
//
//   Extract parent clauses for feature ENIGMA computation.
//
// Global Variables: -
//
// Side Effects    : via parents
//
/----------------------------------------------------------------------*/
void EnigmaticExtractParents(Clause_p clause, PStack_p parents)
{
   /* Follow copies made for --proof-object=3 to the original inference. */
   Clause_p parent;
   while((parent = ClauseStepParent(clause)))
   {
      clause = parent;
   }
   if(!clause->derivation)
   {
      return;
   }

   PStackPointer j = 0;
   while(j < PStackGetSP(clause->derivation))
   {
      DerivationCode op = PStackElementInt(clause->derivation, j);
      bool skip = DPOpGetOpCode(op) <= DOEvalAnswers;
      j++;
      /* Advance over every argument, including numbers and terms. */
      for(int n=1; n<=DC_MAX_ARGS && DCOpHasArg(op,n); n++, j++)
      {
         if(!skip && DCOpHasCnfArg(op,n))
         {
            PStackPushP(parents, PStackElementP(clause->derivation, j));
         }
      }
   }
}


Clause_p EnigmaticFormulaToClause(WFormula_p formula, EnigmaticInfo_p info)
{
   Clause_p encode;
   if (formula->is_clause) 
   {
      encode = WFormClauseToClause(formula);
   }
   else
   {
      Eqn_p lits = EqnAlloc(formula->tformula, info->bank->true_term, info->bank, true);
      encode = ClauseAlloc(lits);
   }
   return encode;
}

void EnigmaticClause(EnigmaticVector_p vector, Clause_p clause, EnigmaticInfo_p info)
{
   if (vector->clause) 
   {
      EnigmaticClauseBlock(vector->clause, clause, info);
      if (OutputLevel >= 2)
      {
         fprintf(GlobalOut, "#ENIGMA:INFER(%ld): ", clause->ident);
         DerivationStackTSTPPrint(GlobalOut, info->sig, clause->derivation);
         fprintf(GlobalOut, "\n");
         if (clause->derivation) 
         {
            fprintf(GlobalOut, "#ENIGMA:INFER:DEBUG(%ld): ", clause->ident);
            for (PStackPointer j=0; j<PStackGetSP(clause->derivation); j++)
            {
               fprintf(GlobalOut, "%ld ", PStackElementInt(clause->derivation, j));
            }
            fprintf(GlobalOut, "\n");
         }
         fprintf(GlobalOut, "#ENIGMA:CLAUSE: ");
         ClausePrint(GlobalOut, clause, true);
         fprintf(GlobalOut, "\n");
      }
   }
   enigmatic_parents(vector, clause, info);
}

void EnigmaticClauseSet(EnigmaticClause_p enigma, ClauseSet_p set, EnigmaticInfo_p info)
{
   EnigmaticInfoReset(info);
   
   info->var_offset = 0;
   Clause_p anchor = set->anchor;
   for (Clause_p clause=anchor->succ; clause!=anchor; clause=clause->succ)
   {
      update_clause(enigma, info, clause);
   }
   enigma->avg_lit_depth /= enigma->lits;
   update_hists(enigma, info);
   if (enigma->params->use_prios) 
   {
      for (int i=0; i<EFC_PRIOS; i++)
      {
         enigma->prios[i] /= set->members; // average priorities
      }
   }
}

void EnigmaticTheory(EnigmaticVector_p vector, ClauseSet_p axioms, EnigmaticInfo_p info)
{
   if (vector->theory)
   {
      EnigmaticClauseSet(vector->theory, axioms, info);
   }
}

void EnigmaticGoal(EnigmaticVector_p vector, ClauseSet_p goal, EnigmaticInfo_p info)
{
   if (vector->goal)
   {
      EnigmaticClauseSet(vector->goal, goal, info);
   }
}

void EnigmaticProblem(EnigmaticVector_p vector, ClauseSet_p problem, EnigmaticInfo_p info)
{
   if (vector->features->offset_problem == -1)
   {
      return;
   }

   SpecFeature_p spec = SpecFeatureCellAlloc();
   SpecFeaturesCompute(spec, problem, NULL, NULL, info->bank);
   SpecLimits_p limits = CreateDefaultSpecLimits();
   SpecFeaturesAddEval(spec, limits);

   vector->problem_features[ 0] = spec->axiomtypes;
   vector->problem_features[ 1] = spec->goaltypes;
   vector->problem_features[ 2] = spec->eq_content;
   vector->problem_features[ 3] = spec->ng_unit_content;
   vector->problem_features[ 4] = spec->ground_positive_content;
   vector->problem_features[ 5] = spec->goals_are_ground;
   vector->problem_features[ 6] = spec->set_clause_size;
   vector->problem_features[ 7] = spec->set_literal_size;
   vector->problem_features[ 8] = spec->set_termcell_size;
   vector->problem_features[ 9] = spec->max_fun_ar_class;
   vector->problem_features[10] = spec->avg_fun_ar_class;
   vector->problem_features[11] = spec->sum_fun_ar_class;
   vector->problem_features[12] = spec->max_depth_class;
   vector->problem_features[13] = spec->clauses;
   vector->problem_features[14] = spec->goals;
   vector->problem_features[15] = spec->axioms;
   vector->problem_features[16] = spec->literals;
   vector->problem_features[17] = spec->term_cells;
   vector->problem_features[18] = spec->clause_max_depth;
   vector->problem_features[19] = spec->clause_avg_depth;
   vector->problem_features[20] = spec->unit;
   vector->problem_features[21] = spec->unitgoals;
   vector->problem_features[22] = spec->unitaxioms;
   vector->problem_features[23] = spec->horn;
   vector->problem_features[24] = spec->horngoals;
   vector->problem_features[25] = spec->hornaxioms;
   vector->problem_features[26] = spec->eq_clauses;
   vector->problem_features[27] = spec->peq_clauses;
   vector->problem_features[28] = spec->groundunitaxioms;
   vector->problem_features[29] = spec->positiveaxioms;
   vector->problem_features[30] = spec->groundpositiveaxioms;
   vector->problem_features[31] = spec->groundgoals;
   vector->problem_features[32] = spec->ng_unit_axioms_part;
   vector->problem_features[33] = spec->ground_positive_axioms_part;
   vector->problem_features[34] = spec->max_fun_arity;
   vector->problem_features[35] = spec->avg_fun_arity;
   vector->problem_features[36] = spec->sum_fun_arity;
   vector->problem_features[37] = spec->max_pred_arity;
   vector->problem_features[38] = spec->avg_pred_arity;
   vector->problem_features[39] = spec->sum_pred_arity;
   vector->problem_features[40] = spec->fun_const_count;
   vector->problem_features[41] = spec->fun_nonconst_count;
   vector->problem_features[42] = spec->pred_nonconst_count;             

   SpecFeatureCellFree(spec);
   SpecLimitsCellFree(limits);
}

void EnigmaticInitProblem(EnigmaticVector_p vector, EnigmaticInfo_p info, 
      FormulaSet_p f_axioms, ClauseSet_p axioms)
{
   Clause_p clause;
   ClauseSet_p theory = ClauseSetAlloc();
   ClauseSet_p goal = ClauseSetAlloc();
 
   // if FOF axioms are available, use them
   if (f_axioms->members)
   {
      WFormula_p handle;
      for (handle=f_axioms->anchor->succ; handle!=f_axioms->anchor; handle=handle->succ)
      {
         if (handle->is_type_decl || !FormulaQueryProp(handle, CPInputFormula) || !handle->info)
         {
            continue;
         }
         clause = EnigmaticFormulaToClause(handle, info);
         
         FormulaProperties props = FormulaQueryType(handle);
         ClauseSetInsert(is_goal(props) ? goal : theory, clause);
         // BEGIN
         //fprintf(GlobalOut, "#%s(%d,%d,%p): ", (is_goal(props)?"GOAL":"THEORY"), props, handle->properties, handle->info);
         //ClausePrint(GlobalOut, clause, true);
         //fprintf(GlobalOut, "\n");
         // END
      }
   }
   // else use CNF axioms
   else
   {
      Clause_p anchor = axioms->anchor;
      for (clause=anchor->succ; clause!=anchor; clause=clause->succ)
      {
         if ((!ClauseQueryProp(clause, CPInputFormula)) || (!clause->info))
         {
            continue;
         }
         FormulaProperties props = ClauseQueryTPTPType(clause);
         Clause_p copy = ClauseCopy(clause, info->bank);
         ClauseSetInsert(is_goal(props) ? goal : theory, copy);
         // BEGIN
         //fprintf(GlobalOut, "#%s(%d,%d,%p): ", (is_goal(props)?"GOAL":"THEORY"), props, copy->properties, copy->info);
         //ClausePrint(GlobalOut, clause, true);
         //fprintf(GlobalOut, "\n");
         // END
      }
   }
   
   EnigmaticGoal(vector, goal, info);
   EnigmaticTheory(vector, theory, info);
   
   ClauseSet_p problem = ClauseSetAlloc();
   ClauseSetInsertSet(problem, theory); // this moves(!) clauses
   ClauseSetInsertSet(problem, goal);
   EnigmaticProblem(vector, problem, info);

   ClauseSetFreeClauses(problem); 
   ClauseSetFree(theory);
   ClauseSetFree(goal);
   ClauseSetFree(problem);
}

void EnigmaticInitEval(char* features_filename, EnigmaticInfo_p* info, 
      EnigmaticVector_p* vector, ProofState_p proofstate)
{
   EnigmaticFeatures_p features = EnigmaticFeaturesLoad(features_filename);
   *vector = EnigmaticVectorAlloc(features);
   *info = EnigmaticInfoAlloc();
   (*info)->sig = proofstate->signature;
   (*info)->bank = proofstate->terms;
   (*info)->collect_hashes = false;
}

void EnigmaticInit(EnigmaticModel_p model, ProofState_p proofstate)
{
   EnigmaticInitEval(
      model->features_filename, 
      &model->info, 
      &model->vector, 
      proofstate
   );
   EnigmaticInitProblem(
      model->vector, 
      model->info, 
      proofstate->f_ax_archive, //proofstate->f_axioms, 
      proofstate->axioms
   );
}

double EnigmaticPredict(
   Clause_p clause, 
   EnigmaticModel_p model, 
   void* data,
   FillFunc fill_func, 
   PredictFunc predict_func)
{
   EnigmaticVectorReset(model->vector);
   EnigmaticClause(model->vector, clause, model->info);
   EnigmaticVectorFill(model->vector, fill_func, data);
   return predict_func(data, model);
}

double EnigmaticWeight(double pred, int weight_type, double threshold)
{
   double res = 0;
   switch (weight_type)
   {
   case 0:
      res = 1 + ((EW_POS - pred) * EW_NEG);
      break;
   case 1:
      res = (pred <= threshold) ? EW_NEG : EW_POS; 
      break;
   case 2:
      res = 2.0 - (pred / (1 + fabs(pred)));
      break;
   default:
      Error("ENIGMATIC: Unknown prediction-to-weight function type '%d' (expected 0,1,2).", OTHER_ERROR);
      break;
   }
   return res;
}

void PrintEnigmaticClause(FILE* out, Clause_p clause, 
         EnigmaticVector_p vector, EnigmaticInfo_p info,
         char* cls, char* label)
{
   if (!vector) { return; }

   EnigmaticClause(vector, clause, info);
   fprintf(out, "%s%s", cls, (label ? label : ""));
   PrintEnigmaticVector(out, vector);
	 fputc('\n', out);
   EnigmaticVectorReset(vector);
}

void PrintEnigmaticClauseVectors(FILE* out, Clause_p clause, 
         EnigmaticSetting_p enigmatic, char* label)
{
   if (!enigmatic) { return; }
   PrintEnigmaticClause(out, clause, enigmatic->sel, enigmatic->info, "#SEL# ", label);
   PrintEnigmaticClause(out, clause, enigmatic->gen, enigmatic->info, "#GEN# ", label);
}

/*---------------------------------------------------------------------*/
/*                        End of File                                  */
/*---------------------------------------------------------------------*/

