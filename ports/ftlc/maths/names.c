// The names that a C++ file may not define, as FTLC's own headers do.
float __math_invalidf(float x) { return (x - x) / 0.0f; }
double ftl_sin(double); double sin(double x) { return ftl_sin(x); }
double ftl_cos(double); double cos(double x) { return ftl_cos(x); }
double ftl_tan(double); double tan(double x) { return ftl_tan(x); }
double ftl_atan(double); double atan(double x) { return ftl_atan(x); }
double ftl_asin(double); double asin(double x) { return ftl_asin(x); }
double ftl_acos(double); double acos(double x) { return ftl_acos(x); }
double ftl_expm1(double); double expm1(double x) { return ftl_expm1(x); }
double ftl_log1p(double); double log1p(double x) { return ftl_log1p(x); }
double ftl_atan2(double, double); double atan2(double y, double x) { return ftl_atan2(y, x); }
void ftl_sincos(double, double*, double*); void sincos(double x, double* s, double* c) { ftl_sincos(x, s, c); }
