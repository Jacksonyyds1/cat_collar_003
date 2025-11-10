#ifndef AWS_STARFIELD_CA_PEM_H
#define AWS_STARFIELD_CA_PEM_H

#include <stdint.h>

// Amazon Root CA 1 - Used for AWS S3 HTTPS connections
// This is the correct certificate chain for *.amazonaws.com domains

// Certificate length (without null terminator)
#define AWS_STARFIELD_CA_LENGTH 1188

// External declaration of certificate data
extern const unsigned char aws_starfield_ca[];

#endif // AWS_STARFIELD_CA_PEM_H