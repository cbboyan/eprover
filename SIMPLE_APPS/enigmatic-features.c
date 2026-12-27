/*-----------------------------------------------------------------------

File  : enigmatic-features.c

Author: Stephan Schultz, AI4REASON

Contents
 
  Copyright 2019 by the authors.
  This code is released under the GNU General Public Licence.
  See the file COPYING in the main CLIB directory for details.
  Run "eprover -h" for contact information.

Changes

<1> Sat 17 Aug 2019 05:10:23 PM CEST

-----------------------------------------------------------------------*/

#include <stdio.h>
#include <string.h>
#include <cio_commandline.h>
#include <cio_output.h>
#include <ccl_proofstate.h>
#include <ccl_formula_wrapper.h>
#include <che_enigmaticvectors.h>
#include <cte_lambda.h>

/*---------------------------------------------------------------------*/
/*                  Data types                                         */
/*---------------------------------------------------------------------*/

typedef enum
{
   OPT_NOOPT=0,
   OPT_HELP,
   OPT_VERBOSE,
   OPT_OUTPUT,
   OPT_OUTPUT_MAP,
   OPT_OUTPUT_BUCKETS,
   OPT_FREE_NUMBERS,
   OPT_PROBLEM,
   OPT_TYPES,
   OPT_FEATURES,
   OPT_PREFIX,
   OPT_PREFIX_POS,
   OPT_PREFIX_NEG,
   OPT_JOIN_AVG,
   OPT_JOIN_SUM,
   OPT_JOIN_MAX,
   OPT_MERGE_CLAUSES,
   OPT_CONCAT_CLAUSES,
   OPT_NORMALIZE_HO,
   OPT_PRINT_CLAUSE,
}OptionCodes;


/*---------------------------------------------------------------------*/
/*                        Global Variables                             */
/*---------------------------------------------------------------------*/

OptCell opts[] =
{
   {OPT_HELP, 
      'h', "help", 
      NoArg, NULL,
      "Print a short description of program usage and options."},
   {OPT_VERBOSE, 
      'v', "verbose", 
      OptArg, "1",
      "Verbose comments on the progress of the program."},
   {OPT_OUTPUT,
      'o', "output-file",
      ReqArg, NULL,
      "Redirect output into the named file."},
   {OPT_OUTPUT_MAP,
      'm', "output-map",
      ReqArg, NULL,
      "Write Enigmatic feature info mapping into the named file."},
   {OPT_OUTPUT_BUCKETS,
      'b', "output-buckets",
      ReqArg, NULL,
      "Append Enigmatic feature hashes (buckets info) into the named file."},
   {OPT_FREE_NUMBERS,
      '\0', "free-numbers",
      NoArg, NULL,
      "Treat numbers (strings of decimal digits) as normal free function "
      "symbols in the input. By default, number now are supposed to denote"
      " domain constants and to be implicitly different from each other."},
   {OPT_FEATURES,
      'f', "features",
      ReqArg, NULL,
      "Enigma features specifier string."},
   {OPT_PROBLEM,
      'p', "problem",
      ReqArg, NULL,
      "TPTP problem file goal/theory/problem features embedding."},
   {OPT_TYPES,
      't', "types",
      ReqArg, NULL,
      "TPTP file with additional type definitions (eg. skolem types)."},
   {OPT_PREFIX,
      '\0', "prefix",
      ReqArg, NULL,
      "Prefix the clauses feature vectors with the provided string."},
   {OPT_PREFIX_POS,
      '\0', "prefix-pos",
      NoArg, NULL,
      "Same as --prefix=\"+1 \"."},
   {OPT_PREFIX_NEG,
      '\0', "prefix-neg",
      NoArg, NULL,
      "Same as --prefix=\"-0 \"."},
   {OPT_JOIN_AVG,
      '\0', "avg",
      NoArg, NULL,
      "Compute one average vector and output it instead of the clause vectors."},
   {OPT_JOIN_SUM,
      '\0', "sum",
      NoArg, NULL,
      "Compute the sum of the vectors and output it instead of the clause vectors."},
   {OPT_JOIN_MAX,
      '\0', "max",
      NoArg, NULL,
      "Compute the maximum of the vectors and output it instead of the clause vectors."},
   {OPT_MERGE_CLAUSES,
	  '\0', "merge",
	  NoArg, NULL,
	  "Merge multiple clauses into a single feature vector.  "
	  "Place a semi-colon, ;, after each group of clauses to be merged."},
   {OPT_CONCAT_CLAUSES,
      '\0', "concat",
	  NoArg, NULL,
	  "Use C for the first clause and an implicit copy M for the second, with shared theory "
	  "and goal sections.  Place a semi-colon after every second clause."},
   {OPT_NORMALIZE_HO,
      '\0', "normalize-ho",
      NoArg, NULL,
      "Apply beta/eta normalization (LambdaNormalizeDB) after De Bruijn "
      "conversion for HO (THF) formulas. By default, formulas are parsed raw."},
   {OPT_PRINT_CLAUSE,
      '\0', "print-clause",
      NoArg, NULL,
      "Print each clause/formula (in its internal form) before its feature vector."},
   {OPT_NOOPT,
      '\0', NULL,
      NoArg, NULL,
      NULL}
};

char *outname = NULL;
FILE* MapOut = NULL;
FILE* BucketsOut = NULL;
FunctionProperties free_symb_prop = FPIgnoreProps;
EnigmaticFeatures_p features;
char* problem_file = NULL;
char* types_file = NULL;
//ProblemType problemType = PROBLEM_NOT_INIT;
bool app_encode = false;
char* prefix = "";
bool compute_avg = false;
bool compute_max = false;
bool compute_sum = false;
int compute_joint = 0;
bool merge_clauses = false;
bool concat_clauses = false;
bool ho_normalize = false;
bool print_clause = false;

/*---------------------------------------------------------------------*/
/*                      Forward Declarations                           */
/*---------------------------------------------------------------------*/

CLState_p process_options(int argc, char* argv[]);
void print_help(FILE* out);

/*---------------------------------------------------------------------*/
/*                         Internal Functions                          */
/*---------------------------------------------------------------------*/

static void process_file(char* filename, EnigmaticInfo_p info, EnigmaticVector_p vector)
{
   if (!filename)
   {
      return;
   }

   Scanner_p in = CreateScanner(StreamTypeFile, filename, true, NULL, true);
   ScannerSetFormat(in, TSTPFormat);
   ClauseSet_p wlset = ClauseSetAlloc(); // should stay empty all the time
   FormulaSet_p fset = FormulaSetAlloc();
   StrTree_p skip_includes = NULL;
   FormulaAndClauseSetParse(in, fset, wlset, info->bank, NULL, &skip_includes);
   CheckInpTok(in, NoToken);

   if (vector)
   {
      EnigmaticInitProblem(vector, info, fset, wlset);
   }

   DestroyScanner(in);
   ClauseSetFreeClauses(wlset);
   ClauseSetFree(wlset);
   FormulaSetFreeFormulas(fset);
   FormulaSetFree(fset);
}

static void process_problem(char* problem_file, EnigmaticVector_p vector, EnigmaticInfo_p info)
{
   process_file(problem_file, info, vector);
}

static void process_types(char* types_file, EnigmaticInfo_p info)
{
   process_file(types_file, info, NULL);
}

static void fill_sum(void* data, long idx, float val)
{
   EnigmaticInfo_p info = data;
   info->avgs[idx] += val;
}

static void fill_max(void* data, long idx, float val)
{
   EnigmaticInfo_p info = data;
   info->avgs[idx] = MAX(val, info->avgs[idx]);
}

static Clause_p read_clause(Scanner_p in, EnigmaticInfo_p info)
{
   Clause_p clause;
   if (TestInpId(in, "input_clause|cnf"))
   {
      clause = ClauseParse(in, info->bank);
   }
   else
   {
      WFormula_p formula = WFormulaParse(in, info->bank);
      {
         /* Skip type annotations: WFormulaTSTPParse encodes them as $true=$true
            (via TFormulaPropConstantAlloc). Guard with CPTypeAxiom so that
            non-axiom roles (conjecture, hypothesis, etc.) with a $true body
            are not silently dropped. */
         Term_p tf = formula->tformula;
         TB_p bank = info->bank;
         if (FormulaQueryType(formula) == CPTypeAxiom &&
             (tf == bank->true_term ||
              (tf->f_code == bank->sig->eqn_code && tf->arity == 2 &&
               tf->args[0] == bank->true_term && tf->args[1] == bank->true_term)))
         {
            WFormulaFree(formula);
            return NULL;
         }
      }
      if (problemType == PROBLEM_HO)
      {
         formula->tformula = NamedToDB(formula->tformula);
         if (ho_normalize)
         {
            formula->tformula = LambdaNormalizeDB(formula->tformula);
         }
      }
      clause = EnigmaticFormulaToClause(formula, info);
      WFormulaFree(formula);
   }
   return clause;
}

static void print_vector(FILE* out, EnigmaticVector_p vector, EnigmaticInfo_p info)
{
	 if (!compute_joint)
	  {
		 fprintf(out, "%s", prefix);
		 PrintEnigmaticVector(GlobalOut, vector);
		 fprintf(out, "\n");
	  }
	  else
	  {
		 if (compute_sum || compute_avg)
		 {
			EnigmaticVectorFill(vector, fill_sum, info);
		 }
		 else if (compute_max)
		 {
			EnigmaticVectorFill(vector, fill_max, info);
		 }
	  }
}

static void process_clauses(FILE* out, char* filename, EnigmaticVector_p vector, EnigmaticInfo_p info)
{
   Scanner_p in = CreateScanner(StreamTypeFile, filename, true, NULL, true);
   ScannerSetFormat(in, TSTPFormat);
   Clause_p clause;
   Clause_p clause2;
   ClauseSet_p merge_set = ClauseSetAlloc();
  
   int count = 0;
   while (TestInpId(in, "input_formula|input_clause|fof|cnf|tff|tcf|thf"))
   {
      clause = read_clause(in, info);
      if (!clause) { continue; }
      if (print_clause) { fprintf(out, COMCHAR" "); ClausePrint(out, clause, true); fprintf(out, "\n"); }
      if (merge_clauses)
      {
         ClauseSetInsert(merge_set, clause);
         if (TestInpTok(in, Semicolon))
         {
            AcceptInpTok(in, Semicolon);
            EnigmaticClauseSet(vector->clause, merge_set, info);

            print_vector(out, vector, info);

            count++;
            ClauseSetFreeClauses(merge_set);
            EnigmaticClauseReset(vector->clause);
         }
      }
      else
      {
         if (concat_clauses)
         {
            do
            {
               clause2 = read_clause(in, info);
            } while (!clause2);
            if (print_clause) { fprintf(out, COMCHAR" "); ClausePrint(out, clause2, true); fprintf(out, "\n"); }
            AcceptInpTok(in, Semicolon);
            EnigmaticClauseBlock(vector->clause, clause, info);
            EnigmaticClauseBlock(vector->mother, clause2, info);
            print_vector(out, vector, info);
            EnigmaticVectorReset(vector);
            count++;
            ClauseFree(clause);
            ClauseFree(clause2);
         }
         else
         {
            EnigmaticClause(vector, clause, info);

            print_vector(out, vector, info);

            count++;
            ClauseFree(clause);
            EnigmaticClauseReset(vector->clause);
         }
      }
   }

   if (compute_joint)
   {
      fprintf(out, "%s", prefix);
      int div = compute_avg ? count : 1;
      for (int i=0; i<features->count; i++)
      {
         PrintKeyVal(out, i, info->avgs[i] / div);
      }
      fprintf(out, "\n");
   }

   // Might be good to make sure merge_set is empty at this point.
   ClauseSetFree(merge_set);
   CheckInpTok(in, NoToken);
   DestroyScanner(in);
}

int main(int argc, char* argv[])
{
   int i;
   InitIO(argv[0]);
   CLState_p args = process_options(argc, argv);
   //SetMemoryLimit(2L*1024*MEGA);
   OutputFormat = TSTPFormat;
   if (outname) { OpenGlobalOut(outname); }
   ProofState_p state = ProofStateAlloc(free_symb_prop);
   EnigmaticVector_p vector = EnigmaticVectorAlloc(features);

   EnigmaticInfo_p info = EnigmaticInfoAlloc();
   info->sig = state->signature;
   info->bank = state->terms;
   info->collect_hashes = (BucketsOut != NULL);
   info->avgs = NULL;
   if (compute_joint)
   {
      info->avgs = SizeMalloc(features->count*sizeof(float));
      RESET_ARRAY(info->avgs, features->count);
   }

   process_problem(problem_file, vector, info);
   process_types(types_file, info);
   process_clauses(GlobalOut, args->argv[0], vector, info);
  
   if (MapOut)
   {
      PrintEnigmaticFeaturesInfo(MapOut, features);
      PrintEnigmaticFeaturesMap(MapOut, features);
      fclose(MapOut);
   }
   if (BucketsOut)
   {
      PrintEnigmaticBuckets(BucketsOut, info);
      fclose(BucketsOut);
   }
 
   if (compute_joint) 
   {
      SizeFree(info->avgs, features->count*sizeof(float));
   }
   EnigmaticVectorFree(vector);
   EnigmaticInfoFree(info);
   ProofStateFree(state);
   CLStateFree(args);
   ExitIO();

//#ifdef CLB_MEMORY_DEBUG
//   RegMemCleanUp();
//   MemFlushFreeList();
//   MemDebugPrintStats(stdout);
//#endif

   return 0;
}

/*-----------------------------------------------------------------------
//
// Function: process_options()
//
//   Read and process the command line option, return (the pointer to)
//   a CLState object containing the remaining arguments.
//
// Global Variables: opts, Verbose, TermPrologArgs,
//                   TBPrintInternalInfo 
//
// Side Effects    : Sets variables, may terminate with program
//                   description if option -h or --help was present
//
/----------------------------------------------------------------------*/

CLState_p process_options(int argc, char* argv[])
{
   Opt_p handle;
   CLState_p state;
   char*  arg;
   
   state = CLStateAlloc(argc,argv);
   
   while((handle = CLStateGetOpt(state, &arg, opts)))
   {
      switch(handle->option_code)
      {
         case OPT_VERBOSE:
            Verbose = CLStateGetIntArg(handle, arg);
            break;
         case OPT_HELP: 
            print_help(stdout);
            exit(NO_ERROR);
         case OPT_OUTPUT:
            outname = arg;
            break;
         case OPT_OUTPUT_MAP:
            MapOut = fopen(arg, "w");
            break;
         case OPT_OUTPUT_BUCKETS:
            BucketsOut = fopen(arg, "w");
            break;
         case OPT_FREE_NUMBERS:
            free_symb_prop = free_symb_prop|FPIsInteger|FPIsRational|FPIsFloat;
            break;
         case OPT_FEATURES:
            features = EnigmaticFeaturesParse(arg);
            break;
         case OPT_PROBLEM:
            problem_file = arg;
            break;
         case OPT_TYPES:
            types_file = arg;
            break;
         case OPT_PREFIX:
            prefix = arg;
            break;
         case OPT_PREFIX_POS:
            prefix = "+1 ";
            break;
         case OPT_PREFIX_NEG:
            prefix = "-0 ";
            break;
         case OPT_JOIN_AVG:
            compute_avg = true;
            compute_joint++;
            break;
         case OPT_JOIN_SUM:
            compute_sum = true;
            compute_joint++;
            break;
         case OPT_JOIN_MAX:
            compute_max = true;
            compute_joint++;
            break;
         case OPT_MERGE_CLAUSES:
            merge_clauses = true;
            break;
         case OPT_CONCAT_CLAUSES:
            concat_clauses = true;
            break;
         case OPT_NORMALIZE_HO:
            ho_normalize = true;
            break;
         case OPT_PRINT_CLAUSE:
            print_clause = true;
            break;
         default:
            assert(false);
            break;
      }
   }

   if (concat_clauses && features)
   {
      if (features->offset_clause == -1 || features->offset_mother != -1 ||
          features->offset_father != -1 || features->offset_spirit != -1)
      {
         Error("--concat requires C without explicit parent blocks.", USAGE_ERROR);
      }
      // A bare M inherits C's parameters. Expand before map output and allocation.
      char* spec = DStrView(features->spec);
      char* end = spec[1] == '(' ? strchr(spec, ')') + 1 : spec + 1;
      DStr_p pair = DStrAlloc();
      DStrAppendBuffer(pair, spec, end - spec);
      DStrAppendStr(pair, ":M");
      DStrAppendStr(pair, end);
      EnigmaticFeaturesFree(features);
      features = EnigmaticFeaturesParse(DStrView(pair));
      DStrFree(pair);
   }
   if ((state->argc == 0) && features)
   {
      PrintEnigmaticFeaturesInfo(MapOut ? MapOut : GlobalOut, features);
      PrintEnigmaticFeaturesMap(MapOut ? MapOut : GlobalOut, features);
      if (MapOut) { fclose(MapOut); }
      exit(NO_ERROR);
   }
   if (state->argc != 1)
   {
      print_help(stdout);
      exit(NO_ERROR);
   }
   if (!features)
   {
      Error("Please specify features using the --features option.", USAGE_ERROR);
   }
   if ((features->goal || features->theory || (features->offset_problem != -1)) && !problem_file)
   {
      Error("Please specify the problem file using the --problem option.", USAGE_ERROR);
   }
   if (features->offset_clause == -1)
   {
      Error("Clause features block 'C' is mandatory in the feature specifier!", USAGE_ERROR);
   }
   if (compute_joint > 1)
   {
      Error("Option --max, --avg, and --sum are mutually exclusive. Please select just one of them.", USAGE_ERROR);
   }
   if (merge_clauses && concat_clauses)
   {
	   Error("Options --merge and --concat are mutually exclusive.  Please select just one of them.", USAGE_ERROR);
   }
   
   return state;
}
 
void print_help(FILE* out)
{
   fprintf(out, "\n\
Usage: enigmatic-features [options] list.p\n\
\n\
Make ENIGMA features from TPTP cnf/fof/ttf/tcf clauses/formulas.\n\
\n");
   PrintOptions(stdout, opts, NULL);
}

/*---------------------------------------------------------------------*/
/*                        End of File                                  */
/*---------------------------------------------------------------------*/

