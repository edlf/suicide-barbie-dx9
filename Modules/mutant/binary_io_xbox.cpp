// file_input and file_output for the Xbox: the same classes as binary_io_win32.cpp,
// on the Xbox API, whose CreateFile takes narrow paths (D:\ is the title's own drive).
#include "binary_io_win32.h"
#include "types_ios.h"

#include <xtl.h>

namespace mutant
{
  file_input::file_input( std::string const& name )
  :  mFile( NULL )
  {
    HANDLE file = CreateFile(
      name.c_str(),
      GENERIC_READ,
      FILE_SHARE_READ,
      NULL,
      OPEN_EXISTING,
      FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,
      NULL );

    if( file == INVALID_HANDLE_VALUE ) {
      throw EIoError( IO_NOFILE, "Failed to open `" + name + "' for reading" );
    }
    mFile = file;
  }

  file_input::~file_input() {
    if( mFile ) {
      CloseHandle( (HANDLE)mFile );
    }
  }

  void file_input::read( void* dest, size_t n, int* wasRead )
  {
    DWORD rd = 0;

    bool good = ReadFile( (HANDLE)mFile, dest, (DWORD) n, &rd, NULL ) != 0;

    if( wasRead ) {
      *wasRead = rd;
    }

    if( good && rd == 0 ) {
      throw EIoEof();
    }

    if( !good ) {
      throw EIoError( IO_ERROR, "Failed to read from file" );
    }
  }

  file_output::file_output( std::string const& name )
  :  mFile( NULL )
  {
    HANDLE file = CreateFile(
      name.c_str(),
      GENERIC_WRITE,
      FILE_SHARE_READ,
      NULL,
      CREATE_ALWAYS,
      FILE_ATTRIBUTE_NORMAL,
      NULL );

    if( file == INVALID_HANDLE_VALUE ) {
      throw EIoError( IO_NOFILE, "Failed to open `" + name + "' for writing" );
    }
    mFile = file;
  }

  file_output::~file_output() {
    if( mFile ) {
      CloseHandle( (HANDLE)mFile );
    }
  }

  void file_output::write( void const* src, size_t n, int* wasWritten ) {
    DWORD wr = 0;

    bool good = WriteFile( (HANDLE)mFile, src, (DWORD) n, &wr, NULL ) != 0;

    if( wasWritten  ) {
      *wasWritten = wr;
    }

    if( !good ) {
      throw EIoError( IO_ERROR, "Failed to write to file" );
    }
  }

}
