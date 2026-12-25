/*
 * OpenGrADS BP5 test fixture writer.
 * Added in 2026 and distributed under GNU GPL version 2; see COPYING.
 * ADIOS2 is an optional, separately distributed test dependency.
 */
/*
 * Create a small, deterministic BP5 dataset for the OpenGrADS reader test.
 *
 * Shape order is Z,Y,X for temperature and Y,X for surface_pressure.
 * ADIOS2 steps represent the GrADS T axis.
 *
 * _mask has the same shape as surface_pressure but a name no GrADS
 * descriptor can carry, so a descriptor-free open has to skip it.
 *
 * time is a CF time coordinate, one value per step, which a descriptor-free
 * open turns into the TDEF. --no-time leaves it out, for the fallback.
 * --steps N writes N steps instead of two, for averages long enough to read
 * many steps at once. --long-text N makes the title and the texts of the
 * temperature N characters long.
 *
 * Three fields are not full grids: theta_ref is a Z profile and terrain a
 * Y,X field, both written at the first step only, so they hold for every
 * time; domain_mean is a global value written every step, a time series.
 *
 * --blocks writes another dataset instead: one field of 5 steps in 264
 * blocks each, as a model does that runs on so many processes. Each row of
 * blocks has columns of its own, and the rows are not all of one height. The
 * values are x + 100 y + 10000 z + 100000 t, all counted from 1.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <adios2_c.h>

static void fail_error(adios2_error error, const char *operation)
{
  if (error != adios2_error_none) {
    fprintf(stderr, "bp5_writer: %s failed (ADIOS2 error %d)\n",
            operation, (int)error);
    exit(EXIT_FAILURE);
  }
}

static void *require_handle(void *handle, const char *operation)
{
  if (handle == NULL) {
    fprintf(stderr, "bp5_writer: %s returned a null handle\n", operation);
    exit(EXIT_FAILURE);
  }
  return handle;
}

enum { FIELD_NX = 48, FIELD_NY = 54, FIELD_NZ = 3, FIELD_NT = 5 };

static int write_blocks(const char *path)
{
  const size_t shape[3] = {FIELD_NZ, FIELD_NY, FIELD_NX};
  size_t start[3] = {0, 0, 0}, count[3] = {1, 1, 1};
  float values[FIELD_NX * FIELD_NY];
  adios2_step_status status;
  adios2_adios *adios;
  adios2_io *io;
  adios2_variable *variable;
  adios2_engine *engine;
  size_t t, z, y, x, row, n;

  adios = require_handle(adios2_init_serial(), "adios2_init_serial");
  io = require_handle(adios2_declare_io(adios, "opengrads_bp5_blocks"),
                      "adios2_declare_io");
  fail_error(adios2_set_engine(io, "BP5"), "adios2_set_engine(BP5)");
  variable = require_handle(
      adios2_define_variable(io, "field", adios2_type_float, 3, shape, start,
                             count, adios2_constant_dims_false),
      "adios2_define_variable(field)");
  engine = require_handle(adios2_open(io, path, adios2_mode_write),
                          "adios2_open");
  for (t = 1; t <= FIELD_NT; ++t) {
    fail_error(adios2_begin_step(engine, adios2_step_mode_append, -1.0f, &status),
               "adios2_begin_step");
    for (z = 0; z < FIELD_NZ; ++z) {
      for (row = 0, start[1] = 0; row < 12; ++row, start[1] += count[1]) {
        count[1] = 3 + row % 4;                       /* 3 + 4 + 5 + 6, three times */
        for (start[2] = 0; start[2] < FIELD_NX; start[2] += count[2]) {
          count[2] = 6 + (start[2] == 0 ? row % 3 : 0);
          if (start[2] + count[2] + 6 > FIELD_NX) count[2] = FIELD_NX - start[2];
          start[0] = z;
          for (n = 0, y = start[1]; y < start[1] + count[1]; ++y)
            for (x = start[2]; x < start[2] + count[2]; ++x)
              values[n++] = (float)(x + 1 + 100 * (y + 1) + 10000 * (z + 1) + 100000 * t);
          fail_error(adios2_set_selection(variable, 3, start, count),
                     "adios2_set_selection(field)");
          fail_error(adios2_put(engine, variable, values, adios2_mode_sync),
                     "adios2_put(field)");
        }
      }
    }
    fail_error(adios2_end_step(engine), "adios2_end_step");
  }
  fail_error(adios2_close(engine), "adios2_close");
  fail_error(adios2_finalize(adios), "adios2_finalize");
  return EXIT_SUCCESS;
}

/* Fields of 2 x 3 with names that agree in their first letters or in all that
   follows the last slash: each holds its number, from one, times 100, and more. */
static int write_names(const char *path)
{
  static const char *names[] = {"micro/Mass_Mixing_Ratio_of_Cloud", "micro/Mass_Mixing_Ratio_of_Rain",
                                "other/Mass_Mixing_Ratio_of_Rain", "2m_temperature"};
  const size_t shape[2] = {2, 3}, start[2] = {0, 0};
  float values[6];
  adios2_step_status status;
  adios2_adios *adios;
  adios2_io *io;
  adios2_engine *engine;
  adios2_variable *variable;
  size_t k, n;

  adios = require_handle(adios2_init_serial(), "adios2_init_serial");
  io = require_handle(adios2_declare_io(adios, "opengrads_bp5_names"),
                      "adios2_declare_io");
  fail_error(adios2_set_engine(io, "BP5"), "adios2_set_engine(BP5)");
  engine = require_handle(adios2_open(io, path, adios2_mode_write),
                          "adios2_open");
  fail_error(adios2_begin_step(engine, adios2_step_mode_append, -1.0f, &status),
             "adios2_begin_step");
  for (n = 0; n < sizeof(names)/sizeof(names[0]); ++n) {
    variable = require_handle(
        adios2_define_variable(io, names[n], adios2_type_float, 2, shape, start,
                               shape, adios2_constant_dims_true),
        "adios2_define_variable(names)");
    for (k = 0; k < 6; ++k) values[k] = (float)(100 * (n + 1) + k);
    fail_error(adios2_put(engine, variable, values, adios2_mode_sync),
               "adios2_put(names)");
  }
  fail_error(adios2_end_step(engine), "adios2_end_step");
  fail_error(adios2_close(engine), "adios2_close");
  fail_error(adios2_finalize(adios), "adios2_finalize");
  return EXIT_SUCCESS;
}

int main(int argc, char **argv)
{
  const size_t temp_shape[3] = {2, 3, 4};
  const size_t temp_start[3] = {0, 0, 0};
  const size_t temp_count[3] = {2, 3, 4};
  const size_t ps_shape[2] = {3, 4};
  const size_t ps_start[2] = {0, 0};
  const size_t ps_count[2] = {3, 4};
  const size_t x_shape[1] = {4}, x_start[1] = {0}, x_count[1] = {4};
  const size_t y_shape[1] = {3}, y_start[1] = {0}, y_count[1] = {3};
  const size_t z_shape[1] = {2}, z_start[1] = {0}, z_count[1] = {2};
  const double x_values[4] = {0.0, 1.0, 2.0, 3.0};
  const double y_values[3] = {-1.0, 0.0, 1.0};
  const double z_values[2] = {1000.0, 500.0};
  const double theta_ref[2] = {300.0, 310.0};
  const float temperature_fill = -7777.0f;
  const double pressure_missing = -9999.0;
  adios2_step_status status;
  adios2_adios *adios;
  adios2_io *io;
  adios2_variable *temp_var;
  adios2_variable *ps_var;
  adios2_variable *mask_var;
  adios2_variable *x_var;
  adios2_variable *y_var;
  adios2_variable *z_var;
  adios2_variable *time_var;
  adios2_variable *theta_var;
  adios2_variable *terrain_var;
  adios2_variable *mean_var;
  double time_value, domain_mean;
  double terrain[12];
  int with_time;
  adios2_engine *engine;
  float temperature[24];
  double surface_pressure[12];
  double mask[12];
  size_t step, z, y, x, index, nsteps, length;
  const char *title = "OpenGrADS BP5 attribute fixture";
  const char *temperature_name = "Air temperature";
  char *long_text = NULL;
  int arg;

  if (argc == 3 && strcmp(argv[2], "--blocks") == 0) return write_blocks(argv[1]);
  if (argc == 3 && strcmp(argv[2], "--names") == 0) return write_names(argv[1]);
  with_time = 1;
  nsteps = 2;
  for (arg = 2; arg < argc; ++arg) {
    if (strcmp(argv[arg], "--no-time") == 0) with_time = 0;
    else if (strcmp(argv[arg], "--steps") == 0 && arg + 1 < argc &&
             atoi(argv[arg + 1]) > 0) nsteps = (size_t)atoi(argv[++arg]);
    else if (strcmp(argv[arg], "--long-text") == 0 && arg + 1 < argc &&
             atoi(argv[arg + 1]) > 0) {
      length = (size_t)atoi(argv[++arg]);
      long_text = require_handle(calloc(length + 1, 1), "calloc(long text)");
      memset(long_text, 't', length);
      title = temperature_name = long_text;
    }
    else break;
  }
  if (argc < 2 || arg != argc) {
    fprintf(stderr, "usage: %s OUTPUT.bp [--no-time] [--steps N] [--long-text N]\n"
                    "       %s OUTPUT.bp --blocks\n"
                    "       %s OUTPUT.bp --names\n", argv[0], argv[0], argv[0]);
    return EXIT_FAILURE;
  }

  adios = require_handle(adios2_init_serial(), "adios2_init_serial");
  io = require_handle(adios2_declare_io(adios, "opengrads_bp5_fixture"),
                      "adios2_declare_io");
  fail_error(adios2_set_engine(io, "BP5"), "adios2_set_engine(BP5)");

  temp_var = require_handle(
      adios2_define_variable(io, "temperature", adios2_type_float, 3,
                             temp_shape, temp_start, temp_count,
                             adios2_constant_dims_true),
      "adios2_define_variable(temperature)");
  ps_var = require_handle(
      adios2_define_variable(io, "surface_pressure", adios2_type_double, 2,
                             ps_shape, ps_start, ps_count,
                             adios2_constant_dims_true),
      "adios2_define_variable(surface_pressure)");
  mask_var = require_handle(
      adios2_define_variable(io, "_mask", adios2_type_double, 2,
                             ps_shape, ps_start, ps_count,
                             adios2_constant_dims_true),
      "adios2_define_variable(_mask)");
  x_var = require_handle(
      adios2_define_variable(io, "coordinates/x", adios2_type_double, 1,
                             x_shape, x_start, x_count, adios2_constant_dims_true),
      "adios2_define_variable(coordinates/x)");
  y_var = require_handle(
      adios2_define_variable(io, "coordinates/y", adios2_type_double, 1,
                             y_shape, y_start, y_count, adios2_constant_dims_true),
      "adios2_define_variable(coordinates/y)");
  z_var = require_handle(
      adios2_define_variable(io, "coordinates/z_mid", adios2_type_double, 1,
                             z_shape, z_start, z_count, adios2_constant_dims_true),
      "adios2_define_variable(coordinates/z_mid)");
  theta_var = require_handle(
      adios2_define_variable(io, "theta_ref", adios2_type_double, 1,
                             z_shape, z_start, z_count, adios2_constant_dims_true),
      "adios2_define_variable(theta_ref)");
  terrain_var = require_handle(
      adios2_define_variable(io, "terrain", adios2_type_double, 2,
                             ps_shape, ps_start, ps_count,
                             adios2_constant_dims_true),
      "adios2_define_variable(terrain)");
  mean_var = require_handle(
      adios2_define_variable(io, "domain_mean", adios2_type_double, 0,
                             NULL, NULL, NULL, adios2_constant_dims_true),
      "adios2_define_variable(domain_mean)");
  time_var = NULL;
  if (with_time) {
    time_var = require_handle(
        adios2_define_variable(io, "time", adios2_type_double, 0,
                               NULL, NULL, NULL, adios2_constant_dims_true),
        "adios2_define_variable(time)");
    require_handle(adios2_define_variable_attribute(
                       io, "units", adios2_type_string,
                       "seconds since 2001-02-03 04:05:00", "time", "/"),
                   "adios2_define_variable_attribute(time/units)");
  }
  require_handle(adios2_define_attribute(
                     io, "title", adios2_type_string, title),
                 "adios2_define_attribute(title)");
  require_handle(adios2_define_variable_attribute(
                     io, "long_name", adios2_type_string,
                     temperature_name, "temperature", "/"),
                 "adios2_define_variable_attribute(temperature/long_name)");
  require_handle(adios2_define_variable_attribute(
                     io, "units", adios2_type_string, "K",
                     "temperature", "/"),
                 "adios2_define_variable_attribute(temperature/units)");
  require_handle(adios2_define_variable_attribute(
                     io, "_FillValue", adios2_type_float,
                     &temperature_fill, "temperature", "/"),
                 "adios2_define_variable_attribute(temperature/_FillValue)");
  require_handle(adios2_define_variable_attribute(
                     io, "long_name", adios2_type_string,
                     "Surface pressure", "surface_pressure", "/"),
                 "adios2_define_variable_attribute(surface_pressure/long_name)");
  require_handle(adios2_define_variable_attribute(
                     io, "units", adios2_type_string, "hPa",
                     "surface_pressure", "/"),
                 "adios2_define_variable_attribute(surface_pressure/units)");
  require_handle(adios2_define_variable_attribute(
                     io, "missing_value", adios2_type_double,
                     &pressure_missing, "surface_pressure", "/"),
                 "adios2_define_variable_attribute(surface_pressure/missing_value)");
  require_handle(adios2_define_variable_attribute(
                     io, "units", adios2_type_string, "meter",
                     "coordinates/x", "/"),
                 "adios2_define_variable_attribute(coordinates/x/units)");
  require_handle(adios2_define_variable_attribute(
                     io, "units", adios2_type_string, "meter",
                     "coordinates/y", "/"),
                 "adios2_define_variable_attribute(coordinates/y/units)");
  require_handle(adios2_define_variable_attribute(
                     io, "units", adios2_type_string, "meter",
                     "coordinates/z_mid", "/"),
                 "adios2_define_variable_attribute(coordinates/z_mid/units)");

  engine = require_handle(adios2_open(io, argv[1], adios2_mode_write),
                          "adios2_open");

  for (step = 0; step < nsteps; ++step) {
    for (z = 0; z < 2; ++z) {
    if (step == 0) temperature[6] = temperature_fill;
      for (y = 0; y < 3; ++y) {
        for (x = 0; x < 4; ++x) {
          index = (z * 3 + y) * 4 + x;
          temperature[index] =
              (float)(1000 * step + 100 * z + 10 * y + x);
        }
      }
    }
    for (y = 0; y < 3; ++y) {
      for (x = 0; x < 4; ++x) {
        index = y * 4 + x;
        surface_pressure[index] =
            (double)(900 + 100 * step + 10 * y + x);
      }
    }
    if (step == 0) surface_pressure[5] = -9999.0;
    for (index = 0; index < 12; ++index) mask[index] = (double)(index % 2);
    for (index = 0; index < 12; ++index) terrain[index] = 0.5 + (double)index;
    domain_mean = 50.0 + (double)step;

    fail_error(adios2_begin_step(engine, adios2_step_mode_append, 0.0,
                                 &status),
               "adios2_begin_step");
    if (status != adios2_step_status_ok) {
      fprintf(stderr, "bp5_writer: begin step returned status %d\n",
              (int)status);
      return EXIT_FAILURE;
    }
    fail_error(adios2_put(engine, temp_var, temperature, adios2_mode_sync),
               "adios2_put(temperature)");
    fail_error(adios2_put(engine, ps_var, surface_pressure, adios2_mode_sync),
               "adios2_put(surface_pressure)");
    fail_error(adios2_put(engine, mask_var, mask, adios2_mode_sync),
               "adios2_put(_mask)");
    fail_error(adios2_put(engine, x_var, x_values, adios2_mode_sync),
               "adios2_put(coordinates/x)");
    fail_error(adios2_put(engine, y_var, y_values, adios2_mode_sync),
               "adios2_put(coordinates/y)");
    fail_error(adios2_put(engine, z_var, z_values, adios2_mode_sync),
               "adios2_put(coordinates/z_mid)");
    if (step == 0) {
      fail_error(adios2_put(engine, theta_var, theta_ref, adios2_mode_sync),
                 "adios2_put(theta_ref)");
      fail_error(adios2_put(engine, terrain_var, terrain, adios2_mode_sync),
                 "adios2_put(terrain)");
    }
    fail_error(adios2_put(engine, mean_var, &domain_mean, adios2_mode_sync),
               "adios2_put(domain_mean)");
    if (time_var) {
      time_value = 600.0 * (double)step;
      fail_error(adios2_put(engine, time_var, &time_value, adios2_mode_sync),
                 "adios2_put(time)");
    }
    fail_error(adios2_end_step(engine), "adios2_end_step");
  }

  fail_error(adios2_close(engine), "adios2_close");
  fail_error(adios2_finalize(adios), "adios2_finalize");
  free(long_text);
  return EXIT_SUCCESS;
}
